#include <foundry/fixes/detail/ActorTargets.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <span>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AIBrain;
        using black::AIManager;
        using black::AITarget;
        using black::Character;
        using game::CodeSite;

        /// Registration stack at the native allocation failure branch.
        struct Registration
        {
            Padding<8> Unknown0;      ///< ESI and return address.
            GPointer<Character> Body; ///< The character requesting a slot.
        };

        constexpr auto Inline = std::tuple_size_v<decltype(AIManager::Targets)>; ///< One bit per inline target.
        /// The character allocation loop examined all 32 inline slots.
        constexpr CodeSite Full = { 0x001880D6, "83 C8 FF 5E C2 04 00 83 F9 FF 75 06" };
        /// The manager has just reset the native slots at level startup.
        constexpr CodeSite Clear = { 0x00190F3F, "89 9F A8 0F 00 00 0F 57 C0 89 9F 2C 11 00 00" };
        /// The character-to-target scan immediately before calling AIBrain::Remember.
        constexpr CodeSite Remember = { 0x001A7C28, "8B 44 24 10 50 52 51 E8 ? ? ? ? 5F 5E C2 08 00" };
        /// The equivalent lookup in the stimulus reporting routine.
        constexpr CodeSite Report = { 0x001AD2D7, "8B 5C 24 10 8B 44 24 0C 8B F9 E8 ? ? ? ? 5F 5B" };
        /// Fast membership test during removal of a candidate from a controller.
        constexpr CodeSite Forget = { 0x001D59A1, "85 85 84 02 00 00 74 0F 56 8D B5 60 01 00 00" };
        /// The first visibility filter before the three candidate IDs are compared.
        constexpr CodeSite Visible = { 0x001866BB, "D3 E0 85 D0 75 03 32 C0 C3 33 C0 8B D6 39 0A" };
        /// Close target test after ESI has been saved.
        constexpr CodeSite Near = { 0x00186B4C, "85 82 24 01 00 00 75 04 32 D2 EB 17 33 C0 8B F2" };
        /// Distance test after ESI has been saved.
        constexpr CodeSite Far = { 0x00186BDF, "85 82 24 01 00 00 75 04 32 D2 EB 14 33 C0 8B F2" };
        /// Remembered target test during noise processing.
        constexpr CodeSite Heard = { 0x0018CC21, "D3 E2 85 D6 74 36 8D B0 60 01 00 00 E8" };
        /// Checks whether the recipient knows the reported target.
        constexpr CodeSite Known = { 0x001AB327, "8B 89 84 02 00 00 8B 75 14 23 C8 3B C8" };
        /// New candidates must have been heard and must not already be remembered.
        constexpr CodeSite Notice = { 0x001AB3B6, "8B B0 84 02 00 00 23 F2 3B F2 74 16 85 90 2C 07 00" };

        /// A controller has a separate hearing mask for the targets in every additional bank.
        enum class Action
        {
            Mask,        ///< Suppress a wrapped shift, with no associated hearing state.
            Hear,        ///< Add a target to this listener's awareness.
            ForgetSound, ///< Forget a particular sound source.
            Test,        ///< Select the native success or failure path using the full ID.
            Release      ///< Clear a target for all controllers.
        };

        /// Native bitsets have no bit for an external record.
        struct Shift
        {
            CodeSite Site;                     ///< One native shift instruction.
            Register Bit;                      ///< The shifted operand before the instruction.
            Action Operation = Action::Mask;   ///< Extra storage used by the perception routines.
            Register Observer = Register::ESP; ///< Controller or its embedded Hearing, if relevant.
        };

        /// Updates and tests of inline identity masks, grouped by the bit they shift.
        constexpr Shift Masks[] = {
            { { 0x001ABCEC, "D3 E2 8D 04 7F C7 44 86 08 05 00 00 00" }, Register::EDX, Action::Release },
            { { 0x001A7821, "D3 E6 57 8B BA 24 01 00 00 33 DB F7 D6" }, Register::ESI },
            { { 0x001A7AE8, "D3 E2 8B 0D ? ? ? ? 0B FA 89 BB 24 01 00 00" }, Register::EDX },
            { { 0x0018AF33, "D3 E2 8B 88 84 00 00 00 F7 D2 23 CA" }, Register::EDX },
            { { 0x0018AFB0, "D3 E2 09 90 84 00 00 00 FE C3 46 3B F5" }, Register::EDX },
            { { 0x001B7E6C, "D3 E2 8B 48 70 85 C9 56 57 74 32" }, Register::EDX },
            { { 0x0019FC3D, "D3 E0 8B 4F 2C 56 0B C8 89 4F 2C" }, Register::EAX, Action::Hear, Register::EDI },
            { { 0x0018CD22, "D3 E2 8B 48 2C 5F 5E F7 D2 23 CA" }, Register::EDX, Action::ForgetSound, Register::EAX },
            { { 0x0018C80D, "D3 E0 85 47 2C 74 48 8B 0F 8B 91" }, Register::EAX, Action::Test, Register::EDI },
            { { 0x00193BE5, "D3 E6 23 C6 F7 D8 1B C0 F7 D8 5E C3" }, Register::ESI, Action::Test, Register::EDX },
            { { 0x001931E3, "D3 E7 85 F8 5F 74 42 F3 0F 10 42 5C" }, Register::EDI },
            { { 0x00194C33, "D3 E2 53 89 56 0C E8 ? ? ? ? 0F 28 00" }, Register::EDX },
            { { 0x0019FA79, "D3 E2 85 D0 75 32 8B 9E A4 00 00 00" }, Register::EDX },
            { { 0x0019FAC4, "D3 E3 23 58 28 85 58 24 0F 95 C1" }, Register::EBX },
            { { 0x0019FAE7, "D3 E2 8B 48 24 F7 D3 23 DA 85 D9" }, Register::EDX },
            { { 0x001A84A0, "D3 E3 8D 8F D0 0E 00 00 C7 06 00 00 00 00" }, Register::EBX },
            { { 0x001A9738, "D3 E2 8B 48 28 F7 D1 F7 D6 23 CE 85 CA" }, Register::EDX },
            { { 0x001AD552, "D3 E2 09 57 2C 39 B3 C4 00 00 00" }, Register::EDX, Action::Hear, Register::EDI },
            { { 0x001AD666, "D3 E2 8B 4F 2C F7 D2 23 CA 89 4F 2C" }, Register::EDX, Action::ForgetSound, Register::EDI },
            { { 0x001AD6C5, "D3 E6 F7 D6 23 C6 89 83 2C 07 00 00" }, Register::ESI, Action::ForgetSound, Register::EBX }
        };

        /// Controller reset clears its cached perception and proximity state.
        constexpr CodeSite Recycle = { 0x001D2424, "66 89 9F 08 1F 00 00 66 89 9F 0A 1F 00 00" };

        /// @param manager Holds the table that the native indexed loads use as their origin.
        /// @param page Contains a full bank plus room to align its first index to a twelve-byte stride.
        /// @return First guest index. Subtraction wraps in the same address space as the title.
        std::uint32_t First(AIManager& manager, ActorPage& page) noexcept
        {
            const auto base = GPointer<AITarget>::Of(manager.Targets.data()).GetAddress();
            const auto start = GPointer<std::byte>::Of(page.TargetSpace.data()).GetAddress();
            const auto distance = start - base;
            return static_cast<std::uint32_t>(distance / sizeof(AITarget) + (distance % sizeof(AITarget) != 0));
        }

        /// @param manager AI directory.
        /// @param first First guest index from First().
        /// @return Only the records inside one committed page.
        std::span<AITarget> Records(AIManager& manager, std::uint32_t first) noexcept
        {
            return { (GPointer<AITarget>::Of(manager.Targets.data()) + first).Get(), ActorPage::Size };
        }

        /// @param pages Per-bank hearing masks, preallocated outside AI updates.
        /// @param id Full target ID.
        /// @param brain Observer, except when returning a target to the free list.
        /// @param action Read or change the observer's bit.
        /// @return Whether the observer previously heard the target.
        bool Awareness(std::vector<ActorFactory>& pages, std::uint32_t id, GPointer<AIBrain> brain, Action action)
        {
            auto* manager = AIManager::Get();
            if (!manager)
                return false;
            for (auto& page : pages)
            {
                const auto index = id - First(*manager, *page.GetPage());
                if (index >= ActorPage::Size)
                    continue;
                const auto bit = static_cast<std::uint16_t>(1u << index);
                if (action == Action::Release)
                {
                    for (auto& mask : page.Awareness)
                        mask &= static_cast<std::uint16_t>(~bit);
                    return false;
                }
                if (!brain || brain->Index >= page.Awareness.size())
                    return false;
                auto& mask = page.Awareness[brain->Index];
                const auto previous = (mask & bit) != 0;
                if (action == Action::Hear)
                    mask |= bit;
                if (action == Action::ForgetSound)
                    mask &= static_cast<std::uint16_t>(~bit);
                return previous;
            }
            return false;
        }

        /// @param address Brain containing three scored candidates.
        /// @param id Full guest target index.
        /// @return Whether the actual record is present, independently of the inline filter.
        bool Contains(std::uint32_t address, std::uint32_t id) noexcept
        {
            const auto& targets = GPointer<AIBrain>(address)->Targets;
            return std::ranges::find(targets, static_cast<std::int32_t>(id), &black::TargetRecord::ID) != targets.end();
        }

        /// @param id Guest ID, including the native -1 sentinel.
        /// @return Whether the inline mask cannot represent this ID.
        bool Extended(std::uint32_t id) noexcept
        {
            return id >= Inline && id != UINT32_MAX;
        }
    }

    std::int32_t ActorTargets::Claim(AIManager& manager, ActorPage& page, GPointer<Character> body) noexcept
    {
        if (body)
            for (auto& record : Records(manager, First(manager, page)))
                if (record.Kind == AITarget::Vacant)
                {
                    record.Body = body;
                    record.Kind = 0;
                    return record.ID;
                }
        return -1;
    }

    void ActorTargets::Reset(AIManager& manager, ActorPage& page) noexcept
    {
        auto id = First(manager, page);
        for (auto& entry : Records(manager, id))
            entry = { static_cast<std::int32_t>(id++), AITarget::Vacant, nullptr };
    }

    bool ActorTargets::Available()
    {
        constexpr std::array Sites = { Full, Clear, Remember, Report, Forget, Visible, Near, Far, Heard, Known, Notice, Recycle };
        const game::CodeSearch code(*GetRunner().Machine);
        for (const auto& shift : Masks)
            if (!game::Present(code, "actor target masks", std::span(&shift.Site, 1)))
                return false;
        return game::Present(code, "actor targets", Sites);
    }

    void ActorTargets::Install(HookGroup& hooks, std::vector<ActorFactory>& pages)
    {
        hooks.HookInstruction(Clear.Address, [&pages](InstructionContext& cpu)
        {
            const auto manager = GPointer<AIManager>(cpu.GetRegister(Register::EDI));
            for (auto& page : pages)
            {
                Reset(*manager, *page.GetPage());
                std::ranges::fill(page.Awareness, 0);
            }
        });
        hooks.HookInstruction(Full.Address, [&pages](InstructionContext& cpu)
        {
            auto* manager = AIManager::Get();
            if (!manager || pages.empty() || GPointer<std::uint32_t>::Of(&manager->Occupied).GetAddress() != cpu.GetRegister(Register::EDX))
                return;
            const auto body = GPointer<Registration>(cpu.GetRegister(Register::ESP))->Body;
            if (!body)
                return;
            for (const auto& page : pages)
                if (const auto id = Claim(*manager, *page.GetPage(), body); id >= 0)
                {
                    cpu.GetRegister(Register::EAX) = static_cast<std::uint32_t>(id);
                    cpu.ContinueAt(Full.Address + 3);
                    return;
                }
        });
        const auto lookup = [&](CodeSite site, Register body, Register result)
        {
            hooks.HookInstruction(site.Address, [body, result, &pages](InstructionContext& cpu)
            {
                auto& id = cpu.GetRegister(result);
                const auto actor = GPointer<Character>(cpu.GetRegister(body));
                if (id != UINT32_MAX || pages.empty() || !actor || actor->TargetID < static_cast<std::int32_t>(Inline))
                    return;
                auto* manager = AIManager::Get();
                if (!manager)
                    return;
                const auto index = static_cast<std::uint32_t>(actor->TargetID);
                for (const auto& page : pages)
                {
                    const auto first = First(*manager, *page.GetPage());
                    if (index - first >= ActorPage::Size)
                        continue;
                    const auto& record = Records(*manager, first)[index - first];
                    if (record.Kind == 0 && record.Body == actor)
                        id = index;
                    return;
                }
            });
        };
        lookup(Remember, Register::ESI, Register::EDX);
        lookup(Report, Register::EDX, Register::ECX);
        hooks.HookInstruction(Recycle.Address, [&pages](InstructionContext& cpu)
        {
            const auto brain = GPointer<AIBrain>(cpu.GetRegister(Register::EDI));
            for (auto& page : pages)
                if (brain->Index < page.Awareness.size())
                    page.Awareness[brain->Index] = 0;
        });
        for (const auto& shift : Masks)
            hooks.HookInstruction(shift.Site.Address, [shift, &pages](InstructionContext& cpu)
            {
                const auto id = cpu.GetRegister(Register::ECX);
                if (!Extended(id) || pages.empty())
                    return;
                auto& bit = cpu.GetRegister(shift.Bit);
                bit = 0;
                if (shift.Operation == Action::Mask)
                    return;
                GPointer<AIBrain> observer;
                if (shift.Observer == Register::EDX || shift.Observer == Register::EBX)
                    observer = GPointer<AIBrain>(cpu.GetRegister(shift.Observer));
                else if (shift.Observer != Register::ESP)
                    observer = GPointer<black::Hearing>(cpu.GetRegister(shift.Observer))->Brain;
                const bool heard = Awareness(pages, id, observer, shift.Operation);
                if (shift.Operation != Action::Test)
                    return;
                if (shift.Observer == Register::EDX)
                {
                    cpu.GetRegister(Register::EAX) = heard ? 1u : 0u;
                    cpu.ContinueAt(shift.Site.Address + 4);
                }
                else
                    cpu.ContinueAt(shift.Site.Address + (heard ? 7 : 79));
            });
        hooks.HookInstruction(Forget.Address, [](InstructionContext& cpu)
        {
            const auto id = cpu.GetRegister(Register::EBX);
            if (Extended(id))
                cpu.ContinueAt(Forget.Address + (Contains(cpu.GetRegister(Register::EBP), id) ? 8 : 23));
        });
        for (const auto& site : { Visible, Near, Far })
            hooks.HookInstruction(site.Address, [next = site.Address + (site.Address == Visible.Address ? 9 : 12)](InstructionContext& cpu)
            {
                if (Extended(cpu.GetRegister(Register::ECX)))
                    cpu.ContinueAt(next);
            });
        hooks.HookInstruction(Heard.Address, [](InstructionContext& cpu)
        {
            const auto id = cpu.GetRegister(Register::ECX);
            if (Extended(id))
                cpu.GetRegister(Register::ESI) = Contains(cpu.GetRegister(Register::EAX), id) ? UINT32_MAX : 0;
        });
        hooks.HookInstruction(Known.Address, [](InstructionContext& cpu)
        {
            const auto id = static_cast<std::uint32_t>(GPointer<Character>(cpu.GetRegister(Register::EDI))->TargetID);
            if (Extended(id))
            {
                auto& address = cpu.GetRegister(Register::ECX);
                address = Contains(address, id) ? UINT32_MAX : 0;
                cpu.ContinueAt(Known.Address + 6);
            }
        });
        hooks.HookInstruction(Notice.Address, [&pages](InstructionContext& cpu)
        {
            const auto id = cpu.GetRegister(Register::ECX);
            if (!Extended(id))
                return;
            const auto observer = cpu.GetRegister(Register::EAX);
            const bool add = !Contains(observer, id) && Awareness(pages, id, GPointer<AIBrain>(observer), Action::Test);
            cpu.ContinueAt(Notice.Address + (add ? 20 : 34));
        });
    }
}
