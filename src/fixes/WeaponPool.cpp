#include <foundry/fixes/WeaponPool.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Padding.hpp>
#include <foundry/Runner.hpp>
#include <foundry/fixes/detail/WeaponPages.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <memory>

namespace foundry::fixes
{
    /// USA allocator and return paths. The title scans each array with a signed byte.
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        /// Weapon definitions and the initial instance bank.
        using Database = black::WeaponDatabase;
        /// One live weapon and its borrowed fire modes.
        using Weapon = black::WeaponInstance;

        /// The original arrays have just been cleared together for this attempt.
        constexpr game::CodeSite Cleared = { 0x001CEEFC, "0F 57 C0 8D 46 44 B9 24 00 00 00 5F EB 06 8D 9B 00" };
        /// First byte lookup in each mode scan. EDX and the stack argument must agree at the claim.
        constexpr game::CodeSite Mode = { 0x001C9B14, "8B 42 10 0F BE F3 80 3C 06 01 75 0B FE C3 0F BE F3" };
        /// Native exit when there is no second mode.
        constexpr game::CodeSite NoSecondary = { 0x001C9B7C, "5F 5E C7 85 F8 00 00 00 00 00 00 00 5D 5B C2 0C 00" };
        /// Both modes are released through the database held in EBP.
        constexpr game::CodeSite ReleaseModes = { 0x001C2A45, "8B 7D 0C 3B D7 74 13 8D 64 24 00 FE C0 0F BE C8 8D" };
        /// Standalone removal, from the instance search through occupancy clear.
        constexpr game::CodeSite Remove = { 0x001C9B93, "53 32 C0 3B D1 56 74 16 EB 03 8D 49 00 FE C0 0F BE" };
        constexpr game::CodeSite Removed = { 0x001C9BC6, "C6 04 06 00 5E 5B C3 CC CC CC 51 89 06 53" }; ///< EAX points at the occupancy bytes.
        /// Inventory teardown inlines its own search and reloads the database after releasing the weapon.
        constexpr game::CodeSite Clear = { 0x001C9F2B, "8B 49 04 32 C0 3B D1 74 11 FE C0 0F BE F8 69 FF 10" };
        constexpr game::CodeSite Vacate = { 0x001C9F5D, "8B 42 08 C6 04 07 00 8B 4D 20 8A 44 24 14 C7 04 0E" }; ///< EDX owns the occupancy table.
        /// A full inventory replaces its selected slot before creating a new weapon.
        constexpr game::CodeSite Swap = { 0x001E2A5D, "32 C9 3B D0 74 11 FE C1 0F BE D9 69 DB 10 01 00 00" };
        constexpr game::CodeSite Swapped = { 0x001E2A8F, "C6 04 10 00 8A 44 24 1B EB 06 8B 3D ? ? ? ?" }; ///< EDX points at the occupancy bytes.

        /// Owned by the hook group. All registered paths run on the title thread.
        struct Storage
        {
            /// Release the borrowed owner on hook removal.
            ~Storage();
            WeaponPages Pages; ///< Extra allocations until the title clears the database.
        };

        Storage* Current = nullptr; ///< Borrowed only while the hooks exist.

        Storage::~Storage()
        {
            if (Current == this)
                Current = nullptr;
        }

        /// @param database Active weapon database.
        /// @param id Weapon index after the native byte conversion.
        /// @return Page able to complete the entire allocation, or null on refusal.
        Database* Available(Database& database, std::uint32_t id)
        {
            if (!Current || !Current->Pages.Owns(database))
                return database.CanCreate(id) ? &database : nullptr;
            return Current->Pages.Prepare(*GetRunner().Machine, id);
        }

        /// Arguments preserved by the mode constructor after its register saves.
        struct ModeFrame
        {
            Padding<0x14> Unknown0;       ///< Saved registers and return address.
            GPointer<Database> Allocator; ///< Source of the primary and optional secondary slots.
            std::uint8_t Index;           ///< Zero for primary at 0x1C9B14.
        };

        static_assert(offsetof(ModeFrame, Allocator) == 0x14 && offsetof(ModeFrame, Index) == 0x18);

        /// @param context Mode constructor. USA 0x1C9AE0 retains the database in argument one,
        ///        reuses argument two as the mode number and keeps the initialized weapon in EBP.
        void SelectModes(InstructionContext& context)
        {
            const GPointer<ModeFrame> stack(context.GetRegister(Register::ESP));
            auto* database = stack->Allocator.Get();
            if (!database)
                return;
            const GPointer<Weapon> weapon(context.GetRegister(Register::EBP));
            if (stack->Index)
            {
                // A switch from one to two modes may have released just one slot
                // before a failed reservation. Keep the usable primary in that case.
                const auto* first = database->ModeOccupied.Get();
                if (std::find(first, first + Database::ModeCount, 0) == first + Database::ModeCount)
                    context.ContinueAt(NoSecondary.Address);
                return;
            }

            auto& pages = Current->Pages;
            if (!pages.Owns(*database))
                return;
            const bool pair = weapon->Optics && weapon->Optics->Secondary;
            auto* selected = pages.Modes(*GetRunner().Machine, *weapon, pair);
            if (!selected && pair)
                selected = pages.Modes(*GetRunner().Machine, *weapon, false);
            if (!selected)
            {
                context.ContinueAt(NoSecondary.Address);
                return;
            }
            stack->Allocator = GPointer<Database>::Of(selected);
            context.GetRegister(Register::EDX) = stack->Allocator.GetAddress();
        }

        /// @param context State before both primary and secondary are detached.
        void ReturnModes(InstructionContext& context)
        {
            const auto address = context.GetRegister(Register::EDX);
            if (auto* page = Current->Pages.Extra(address))
                context.GetRegister(Register::EBP) = GPointer<Database>::Of(page).GetAddress();
        }

        /// @param hooks Lifetime of the installed pair.
        /// @param scan Start of the instance search. EDX is the actual instance.
        /// @param base Register holding the first instance.
        /// @param clear Point where the caller clears the occupancy byte. EBX still holds the instance.
        /// @param occupied Register holding the occupancy pointer.
        void ReturnInstance(HookGroup& hooks, game::CodeSite scan, Register base, game::CodeSite clear, Register occupied)
        {
            hooks.HookInstruction(scan.Address, [base](InstructionContext& context)
            {
                if (const auto* page = Current->Pages.Extra(context.GetRegister(Register::EDX)))
                    context.GetRegister(base) = page->Instances.GetAddress();
            });
            hooks.HookInstruction(clear.Address, [occupied](InstructionContext& context)
            {
                const auto address = context.GetRegister(Register::EBX);
                if (const auto* page = Current->Pages.Extra(address))
                {
                    Current->Pages.Revisit(address);
                    context.GetRegister(occupied) = page->Occupied.GetAddress();
                }
            });
        }
    }

    void WeaponPool::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { Cleared, Mode, NoSecondary, ReleaseModes, Remove, Removed, Clear, Vacate, Swap, Swapped };
        if (!Database::Current || !Database::Create || !Weapon::Initialize || !Weapon::Release ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "weapon pages", Sites))
            return;
        const auto storage = std::make_shared<Storage>();
        Current = storage.get();
        hooks.HookInstruction(Cleared.Address, [storage](InstructionContext& context)
        {
            const GPointer<Database> database(context.GetRegister(Register::ESI));
            if (database && database == *Database::Current)
                storage->Pages.Reset(*database);
        });
        hooks.HookFunction(Database::Create, [](auto& original, GPointer<Database> root, GPointer<black::Character> owner, std::uint32_t id, std::uint32_t flags)
        {
            auto* page = root ? Available(*root, static_cast<std::uint8_t>(id)) : nullptr;
            if (!page)
                return GPointer<Weapon>();
            return original(GPointer<Database>::Of(page), owner, id, flags);
        });
        hooks.HookInstruction(Mode.Address, &SelectModes);
        hooks.HookInstruction(ReleaseModes.Address, &ReturnModes);
        ReturnInstance(hooks, Remove, Register::ECX, Removed, Register::EAX);
        ReturnInstance(hooks, Swap, Register::EAX, Swapped, Register::EDX);
        hooks.HookInstruction(Clear.Address, [](InstructionContext& context)
        {
            if (auto* page = Current->Pages.Extra(context.GetRegister(Register::EDX)))
                context.GetRegister(Register::ECX) = GPointer<Database>::Of(page).GetAddress();
        });
        hooks.HookInstruction(Vacate.Address, [](InstructionContext& context)
        {
            const auto address = context.GetRegister(Register::EBX);
            if (auto* page = Current->Pages.Extra(address))
            {
                Current->Pages.Revisit(address);
                context.GetRegister(Register::EDX) = GPointer<Database>::Of(page).GetAddress();
            }
        });
    }

    bool WeaponPool::Prepare(Database& database, std::uint32_t id)
    {
        return Available(database, id) != nullptr;
    }

    std::size_t WeaponPool::GetCapacity(const Database& database) noexcept
    {
        return Database::InstanceCount * (1 + (Current && Current->Pages.Owns(database) ? Current->Pages.GetSize() : 0));
    }

    Weapon* WeaponPool::Find(Database& database, std::size_t index) noexcept
    {
        if (index >= GetCapacity(database))
            return nullptr;
        auto& page = index < Database::InstanceCount ? database : Current->Pages.Get(index / Database::InstanceCount - 1);
        const auto local = index % Database::InstanceCount;
        return page.Instances && page.Occupied && page.Occupied[local] ? page.Instances.Get() + local : nullptr;
    }

    std::optional<std::size_t> WeaponPool::Index(const Database& database, const Weapon& weapon) noexcept
    {
        return Current ? Current->Pages.Index(database, weapon) : WeaponPages().Index(database, weapon);
    }

    bool WeaponPool::Release(Database& database, Weapon& weapon)
    {
        const auto index = Index(database, weapon);
        if (!index || !Weapon::Release || !Weapon::Release(GPointer<Weapon>::Of(&weapon)))
            return false;
        auto& page = *index < Database::InstanceCount ? database : Current->Pages.Get(*index / Database::InstanceCount - 1);
        page.Occupied[*index % Database::InstanceCount] = 0;
        if (Current)
            Current->Pages.Revisit(GPointer<Weapon>::Of(&weapon).GetAddress());
        return true;
    }
}
