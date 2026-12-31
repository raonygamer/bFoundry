#include <foundry/arsenal/AmmoRegistry.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace foundry::arsenal
{
    /// The title's own kinds and the instructions that index their storage.
    namespace
    {
        using bjit::guest::Address;
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::Character;
        using black::Inventory;
        using black::Loadout;
        using black::World;

        /// BLACK's kinds in the order Inventory::Ammo keeps them, named for the weapons that use each.
        constexpr std::array<std::string_view, AmmoRegistry::RetailKinds> RetailNames = {
            "black:pistol",
            "black:shotgun",
            "black:smg",
            "black:rifle",
            "black:rocket",
            "black:launched_grenade",
            "black:sniper",
            "black:hand_grenade",
            "black:heavy",
            "black:magnum",
        };

        /// An instruction that finds a reserve at [Base + Kind * 2 + Displacement].
        ///
        /// @note After each, the title uses Base again only for the same reserve or not at all.
        struct ReserveSite
        {
            game::CodeSite Code;      ///< The first instruction to use the pair.
            Register Base;            ///< Inventory, or the object that holds it.
            Register Kind;            ///< WeaponOptics::AmmoKind of the weapon concerned.
            Address Displacement = 0; ///< Where the inventory is in the object in Base.
        };

        /// Inventory of the first player in a World.
        constexpr Address InWorld = offsetof(World, Local) + offsetof(Character, Carried);
        /// Inventory in its Character.
        constexpr Address InCharacter = offsetof(Character, Carried);

        /// Instructions that access ammunition by kind in an inventory.
        constexpr std::array<ReserveSite, 20> Reserves = {
            {
                { { { 0x001BAADF }, "0F B7 04 42 0F B6 49 60 99 F7 F9" }, Register::EDX, Register::EAX },
                { { { 0x001BAF51 }, "66 8B 34 4A 66 85 F6 74 0D 4E 66 89 34" }, Register::EDX, Register::ECX },
                { { { 0x001BAF93 }, "66 01 34 41 66 8B 34 45" }, Register::ECX, Register::EAX },
                { { { 0x001BAFC2 }, "66 8B 0C 47 66 3B CE 73 09 66 C7 04" }, Register::EDI, Register::EAX },
                { { { 0x001BB0C1 }, "66 83 3C 4A 00 77 08 C6 80 0B 01 00 00 01" }, Register::EDX, Register::ECX },
                { { { 0x001BB19A }, "66 83 3C 77 00 5F 5E 77 07 66 83 78 18 00 7E 0A" }, Register::EDI, Register::ESI },
                { { { 0x001BB35E }, "66 83 3C 4A 00 76 39 8B 8E F4 00 00 00 0F" }, Register::EDX, Register::ECX },
                { { { 0x001BED69 }, "0F B7 84 42 A8 02 00 00 0F B6 4E 60 99 F7 F9 84" }, Register::EDX, Register::EAX, InWorld },
                { { { 0x001C27BE }, "0F B7 84 50 78 02 00 00 0F B6 59 60 99 F7 FB 88 46 1A" }, Register::EAX, Register::EDX, InCharacter },
                { { { 0x001DF060 }, "66 83 3C 4A 00 77 09 C6 80 0B 01 00 00 01" }, Register::EDX, Register::ECX },
                { { { 0x001DF0AC }, "66 83 3C 4A 00 77 09 C6 80 0B 01 00 00 01" }, Register::EDX, Register::ECX },
                { { { 0x001E2AE9 }, "66 83 3C 47 00 77 08 88 91 0B 01 00 00 EB" }, Register::EDI, Register::EAX },
                { { { 0x001EF197 }, "66 39 34 4A 76 20 8A 85 01 01 00 00 84" }, Register::EDX, Register::ECX },
                { { { 0x001EF4D7 }, "66 83 3C 56 00 76 1A 0F BF 40 18 3B 41 60 74" }, Register::ESI, Register::EDX },
                { { { 0x001EFC26 }, "66 89 04 4A 8B 85 F4 00 00 00 66 83 78 18 00 75" }, Register::EDX, Register::ECX },
                { { { 0x001EFC43 }, "66 83 3C 50 00 77 07 C6 85 0B 01 00 00 01" }, Register::EAX, Register::EDX },
                { { { 0x001EFCCC }, "8D 34 50 0F B7 06 99 F7 FF 84 C0 75 2D 8B" }, Register::EAX, Register::EDX },
                // The HUD adds 0x480 to the kind for each player after the first. BLACK has only the first.
                { { { 0x00134EE2 }, "0F B7 84 41 A8 02 00 00 8B F7 89 87 4C 01 00 00 E8" }, Register::ECX, Register::EAX, InWorld },
                { { { 0x0013A98C }, "66 8B 8C 41 A8 02 00 00 0F B7 C1 39 87 4C 01 00 00" }, Register::ECX, Register::EAX, InWorld },
                { { { 0x0013AEC4 }, "0F B7 84 51 A8 02 00 00 8B F7 89 87 4C 01 00 00 E8" }, Register::ECX, Register::EDX, InWorld },
            },
        };

        /// mov si, [eax*2 + Limits], as a magazine's rounds go back to the reserve.
        constexpr game::CodeSite ReturnLimit = { { 0x001BAF97 }, "66 8B 34 45 ? ? ? ? 57 66 8B 3C 41 66 3B FE" };
        /// An ammunition box compares the reserve of the kind in EAX with its limit.
        constexpr game::CodeSite BoxCheck = { { 0x001EAE7B }, "66 8B 34 41 66 3B 34 45 ? ? ? ? 75 15 6A 01" };
        /// Refuses the box and shows the HUD's full notice.
        constexpr game::CodeSite BoxRefused = { { 0x001EAE89 }, "6A 01 53 6A 01 32 C0 E8" };
        /// Adds the box's rounds, the inventory still in ECX, the kind in EAX and the box in EDX.
        constexpr game::CodeSite BoxTaken = { { 0x001EAE9E }, "0F B7 52 10 52 E8" };
        /// mov [esi + edx*4 + Loadout::Ammo], ecx, for each weapon a mission starts with. EDI holds the database.
        constexpr std::array<game::CodeSite, 2> StartRounds = { { { { 0x001B791F }, "89 4C 96 14 8B 0F 8B 51 04 8B 44 02 08 8B 48 60 8B 46" }, { { 0x001B795E }, "89 4C 96 14 8B 0F 8B 51 04 8B 44 02 08 8B" } } };
        /// The respawn gives the character in EBX the ten reserves of its Checkpoint, after ResetAmmo.
        constexpr game::CodeSite Restore = { { 0x001DEFE5 }, "BA ? ? ? ? 2B D6 8B C6 8D 8B D4 03 00 00 89 54 24 1C" };

        /// @param object Inventory or loadout in the title's memory.
        /// @tparam T Its layout.
        /// @return The address its added reserves are kept under.
        template <typename T>
        Address Of(const T& object) noexcept
        {
            return GPointer<const T>::Of(&object).GetAddress();
        }

        /// @param code Search bound to the running executable.
        /// @return Whether all the code is as described.
        bool Verify(const game::CodeSearch& code)
        {
            std::vector<game::CodeSite> sites = { ReturnLimit, BoxCheck, BoxRefused, BoxTaken, StartRounds[0], StartRounds[1], Restore };
            std::ranges::transform(Reserves, std::back_inserter(sites), &ReserveSite::Code);
            return Inventory::Limits && Inventory::AddAmmo && Inventory::TakeAmmo && Inventory::ResetAmmo && Loadout::Save && Loadout::SetDefault && World::Current &&
                   game::Present(code, "ammunition kinds", sites);
        }
    }

    AmmoRegistry::AmmoRegistry(bjit::guest::Machine& guestMachine) :
        machine(guestMachine),
        added(RetailKinds, AmmoReserves::Width),
        hooks(guestMachine)
    {
        if (!Verify(game::CodeSearch(machine)) || !reserves.Prepare(machine))
            return;
        RedirectReserves();
        ReplaceTransfers();
        KeepCheckpoints();
        available = true;
    }

    std::optional<std::uint32_t> AmmoRegistry::Register(AmmoType type)
    {
        if (!available || std::ranges::contains(RetailNames, type.Name))
            return std::nullopt;
        const auto kind = added.Add(type);
        if (kind)
            Logger::Info("arsenal: ammunition {} is {}, limit {}", *kind, type.Name, type.Limit);
        else
            Logger::Error("arsenal: ammunition {} refused, {} of {} kinds used", type.Name, added.GetSize(), AmmoReserves::Width);
        return kind;
    }

    std::optional<std::uint32_t> AmmoRegistry::Find(std::string_view name) const noexcept
    {
        if (const auto retail = std::ranges::find(RetailNames, name); retail != RetailNames.end())
            return static_cast<std::uint32_t>(retail - RetailNames.begin());
        return added.Find(name);
    }

    std::string_view AmmoRegistry::GetName(std::uint32_t kind) const noexcept
    {
        if (kind < RetailKinds)
            return RetailNames[kind];
        const AmmoType* const type = added.Get(kind);
        return type ? std::string_view(type->Name) : std::string_view();
    }

    std::uint16_t AmmoRegistry::GetLimit(std::uint32_t kind) const noexcept
    {
        if (kind < RetailKinds)
            return Inventory::Limits ? Inventory::Limits.Get()[kind] : 0;
        const AmmoType* const type = added.Get(kind);
        return type ? type->Limit : 0;
    }

    std::uint16_t AmmoRegistry::GetReserve(const black::Inventory& inventory, std::uint32_t kind) const noexcept
    {
        return kind < RetailKinds ? inventory.Ammo[kind] : Load(Of(inventory), kind);
    }

    std::uint32_t AmmoRegistry::GetReserve(const black::Loadout& loadout, std::uint32_t kind) const noexcept
    {
        return kind < RetailKinds ? loadout.Ammo[kind] : Load(Of(loadout), kind);
    }

    std::uint16_t AmmoRegistry::SetReserve(black::Inventory& inventory, std::uint32_t kind, std::uint32_t rounds)
    {
        const auto count = static_cast<std::uint16_t>(std::min<std::uint32_t>(rounds, GetLimit(kind)));
        if (kind < RetailKinds)
            inventory.Ammo[kind] = count;
        else if (Owns(kind))
            Edit(Of(inventory), kind) = count;
        return count;
    }

    std::uint32_t AmmoRegistry::SetReserve(black::Loadout& loadout, std::uint32_t kind, std::uint32_t rounds)
    {
        const auto count = static_cast<std::uint16_t>(std::min<std::uint32_t>(rounds, GetLimit(kind)));
        if (kind < RetailKinds)
            loadout.Ammo[kind] = count;
        else if (Owns(kind))
            Edit(Of(loadout), kind) = count;
        return count;
    }

    std::uint16_t AmmoRegistry::Add(Inventory& inventory, std::uint32_t kind, std::uint32_t rounds)
    {
        const std::uint32_t before = GetReserve(inventory, kind);
        const std::uint32_t limit = GetLimit(kind);
        if (before >= limit)
            return 0;
        return static_cast<std::uint16_t>(SetReserve(inventory, kind, before + std::min(rounds, limit - before)) - before);
    }

    bool AmmoRegistry::Take(Inventory& inventory, std::uint32_t kind, std::uint32_t rounds)
    {
        const std::uint32_t before = GetReserve(inventory, kind);
        if (before < rounds)
            return false;
        SetReserve(inventory, kind, before - rounds);
        return true;
    }

    std::uint16_t AmmoRegistry::Load(Address owner, std::uint32_t kind) const noexcept
    {
        const AmmoReserves::Block* const block = Owns(kind) ? reserves.Find(owner) : nullptr;
        return block ? (*block)[kind - RetailKinds] : 0;
    }

    std::uint16_t& AmmoRegistry::Edit(Address owner, std::uint32_t kind)
    {
        return reserves.Access(machine, owner)[kind - RetailKinds];
    }

    void AmmoRegistry::Copy(Address from, Address to)
    {
        const AmmoReserves::Block* const source = reserves.Find(from);
        if (!source)
        {
            reserves.Clear(to);
            return;
        }
        const AmmoReserves::Block kept = *source;
        reserves.Access(machine, to) = kept;
    }

    void AmmoRegistry::RedirectReserves()
    {
        for (const ReserveSite& site : Reserves)
        {
            hooks.HookInstruction(site.Code.Address, [this, base = site.Base, kind = site.Kind, displacement = site.Displacement](InstructionContext& context)
            {
                if (!Owns(context.GetRegister(kind)))
                    return;
                std::uint32_t& object = context.GetRegister(base);
                const auto block = GPointer<AmmoReserves::Block>::Of(&reserves.Access(machine, object + displacement)).GetAddress();
                // The kind still counts BLACK's ten, which are not in the block.
                object = block - static_cast<Address>(RetailKinds * sizeof(std::uint16_t)) - displacement;
            });
        }
        hooks.HookInstruction(ReturnLimit.Address, [this](InstructionContext& context)
        {
            const std::uint32_t kind = context.GetRegister(Register::EAX);
            if (!Owns(kind))
                return;
            std::uint32_t& limit = context.GetRegister(Register::ESI);
            limit = (limit & 0xFFFF0000u) | GetLimit(kind);
            context.Skip();
        });
        hooks.HookInstruction(BoxCheck.Address, [this](InstructionContext& context)
        {
            const std::uint32_t kind = context.GetRegister(Register::EAX);
            if (!Owns(kind))
                return;
            const bool full = Load(context.GetRegister(Register::ECX), kind) >= GetLimit(kind);
            context.ContinueAt(full ? BoxRefused.Address : BoxTaken.Address);
        });
    }

    void AmmoRegistry::ReplaceTransfers()
    {
        // The title was compiled as a whole, so callers may count on XMM registers these functions leave alone.
        constexpr bjit::guest::BindingTraits KeepAll;
        hooks.HookFunction(Inventory::AddAmmo, [this](auto& original, GPointer<Inventory> inventory, std::uint32_t kind, std::uint32_t rounds)
        {
            if (Owns(kind))
                Add(*inventory, kind, rounds & 0xFFFFu);
            else
                original(inventory, kind, rounds);
        }, KeepAll);
        hooks.HookFunction(Inventory::TakeAmmo, [this](auto& original, GPointer<Inventory> inventory, std::uint32_t kind, std::uint32_t rounds) -> bool
        {
            return Owns(kind) ? Take(*inventory, kind, rounds & 0xFFu) : original(inventory, kind, rounds);
        }, KeepAll);
        hooks.HookFunction(Inventory::ResetAmmo, [this](auto& original, GPointer<Inventory> inventory)
        {
            reserves.Clear(inventory.GetAddress());
            original(inventory);
        }, KeepAll);
    }

    void AmmoRegistry::KeepCheckpoints()
    {
        hooks.HookFunction(Loadout::SetDefault, [this](auto& original, GPointer<Loadout> loadout, GPointer<const void> start)
        {
            reserves.Clear(loadout.GetAddress());
            original(loadout, start);
        });
        for (const game::CodeSite& site : StartRounds)
        {
            hooks.HookInstruction(site.Address, [this](InstructionContext& context)
            {
                const std::uint32_t kind = context.GetRegister(Register::EDX);
                if (!Owns(kind))
                    return;
                SetReserve(*GPointer<Loadout>(context.GetRegister(Register::ESI)), kind, context.GetRegister(Register::ECX));
                context.Skip();
            });
        }
        hooks.HookFunction(Loadout::Save, [this](auto& original, GPointer<Loadout> loadout, std::uint32_t checkpoint)
        {
            original(loadout, checkpoint);
            if (World* const world = World::Get(); world && !loadout->Player)
                Copy(Of(world->Local.Carried), loadout.GetAddress());
        });
        hooks.HookInstruction(Restore.Address, [this](InstructionContext& context)
        {
            const GPointer<Character> character(context.GetRegister(Register::EBX));
            Copy(Of(character->Checkpoint), Of(character->Carried));
        });
    }
}
