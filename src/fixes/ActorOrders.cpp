#include <foundry/fixes/detail/ActorOrders.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/fixes/ActorCapacity.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AIBrain;
        using black::AIManager;
        using black::Character;
        using black::Formation;
        using game::CodeSite;

        /// Native order membership is advisory. Each order still gets its own virtual
        /// attach or detach call with the full controller pointer.
        struct Membership
        {
            CodeSite Site;                  ///< Shift by the controller index in ECX.
            Register Bit;                   ///< Source of the word-sized inline mask.
            Register Group = Register::ESP; ///< Formation pointer, or ESP for a regular order.
            bool Joining = false;           ///< An existing member leaves on the inverse operation.
        };

        /// Native membership shifts in order, formation and controller cleanup paths.
        constexpr Membership Changes[] = {
            { { 0x00183EEC, "D3 E6 52 8B C8 F7 D6 66 21 70 1C 8B" }, Register::ESI },
            { { 0x00183F0C, "D3 E6 52 8B C8 66 09 70 1C 8B 30 FF" }, Register::ESI },
            { { 0x00185E89, "D3 E7 52 8B C8 F7 D7 66 21 78 1C 8B" }, Register::EDI },
            { { 0x00185ECE, "D3 E6 52 8B C8 66 09 70 1C 8B 30 FF" }, Register::ESI },
            { { 0x0018930B, "D3 E0 66 23 02 66 F7 D8 1B C0 F7 D8" }, Register::EAX },
            { { 0x0018932B, "D3 E2 F7 D2 66 21 10 C3 CC CC CC CC" }, Register::EDX },
            { { 0x0018934B, "D3 E2 66 09 10 C3 CC CC CC CC CC CC" }, Register::EDX },
            { { 0x0018B079, "D3 E7 52 8B C8 F7 D7 66 21 78 1C 8B" }, Register::EDI },
            { { 0x0019303D, "D3 E3 52 8B C8 F7 D3 66 21 58 1C 8B" }, Register::EBX },
            { { 0x0019327B, "D3 E7 52 8B C8 F7 D7 66 21 78 1C 8B" }, Register::EDI },
            { { 0x0019737B, "D3 E2 50 F7 D2 66 21 50 20 E8" }, Register::EDX, Register::EAX, false },
            { { 0x0019739B, "D3 E2 50 66 09 50 20 E8" }, Register::EDX, Register::EAX, true },
            { { 0x0019E768, "D3 E2 50 8B CF 66 09 57 1C 8B 17 FF" }, Register::EDX },
            { { 0x0019E802, "D3 E7 52 8B C8 66 09 78 1C 8B 38 FF" }, Register::EDI },
            { { 0x001A17A1, "D3 E6 52 66 09 72 20 E8" }, Register::ESI, Register::EDX, true },
            { { 0x001A1801, "D3 E6 52 F7 D6 66 21 72 20 E8" }, Register::ESI, Register::EDX, false },
            { { 0x001A1915, "D3 E2 56 66 09 56 20 E8" }, Register::EDX, Register::ESI, true },
            { { 0x001A1974, "D3 E6 52 F7 D6 66 21 72 20 E8" }, Register::ESI, Register::EDX, false },
            { { 0x001A66B1, "D3 E7 52 8B C8 66 09 78 1C 8B 38 FF" }, Register::EDI },
            { { 0x001A685A, "D3 E2 50 8B CF 66 09 57 1C 8B 17 FF" }, Register::EDX },
            { { 0x001A6B54, "D3 E7 52 8B C8 66 09 78 1C 8B 38 FF" }, Register::EDI },
            { { 0x001A6D5A, "D3 E2 50 8B CF 66 09 57 1C 8B 17 FF" }, Register::EDX },
            { { 0x001A6F9B, "D3 E2 50 8B CF 66 09 57 1C 8B 17 FF" }, Register::EDX },
            { { 0x001A7323, "D3 E7 52 8B C8 66 09 78 1C 8B 38 FF" }, Register::EDI },
            { { 0x001A7664, "D3 E2 50 8B CF 66 09 57 1C 8B 17 FF" }, Register::EDX },
            { { 0x001ACE69, "D3 E7 52 8B C8 66 09 78 1C 8B 38 FF" }, Register::EDI },
            { { 0x001D5A1A, "D3 E2 F7 D2 66 21 95 08 1F 00 00 8B" }, Register::EDX },
            { { 0x001D5A30, "D3 E2 F7 D2 66 21 95 0A 1F 00 00 5D" }, Register::EDX },
        };

        /// Type 9 orders (0x188FE6) have an owner byte followed by two alignment bytes
        /// before the destination at 0x2C. The native signed comparisons only need
        /// occupied versus free. Store the wide index in that gap for marked owners.
        struct Assignment
        {
            static constexpr std::int8_t Extended = INT8_MAX; ///< Neither -1 nor a native controller.
            Padding<0x29> Unknown0;                           ///< Script header and order state.
            std::int8_t Owner;                                ///< Original -1 clears both representations.
            std::uint16_t Index;                              ///< Read only when Owner is Extended.
            GPointer<void> Destination;                       ///< Native reference used by 0x1ACCFA.
        };

        static_assert(offsetof(Assignment, Index) == 0x2A && offsetof(Assignment, Destination) == 0x2C);

        /// Each identity comparison sign-extends the byte before fetching the candidate.
        struct Read
        {
            CodeSite Site;   ///< MOVSX instruction.
            Register Order;  ///< Script assignment.
            Register Result; ///< Complete controller number.
        };

        /// The order records its owner after copying the destination.
        constexpr CodeSite Assign = { 0x001ACD11, "88 50 29 8B 5E 08 F3 0F 11 4C 24 10" };
        /// Owner comparisons against AIBrain::Index, including the detach path.
        constexpr Read Readers[] = {
            { { 0x001810B3, "0F BE 40 29 8B 49 08 2B 81 04 1F 00 00" }, Register::EAX, Register::EAX },
            { { 0x00183CF0, "0F BE 41 29 8B 54 24 04 39 82 04 1F 00 00" }, Register::ECX, Register::EAX },
            { { 0x0018AEB3, "0F BE 50 29 8B 41 08 3B 90 04 1F 00 00 75 08" }, Register::EAX, Register::EDX },
            { { 0x0018AED3, "0F BE 50 29 8B 41 08 3B 90 04 1F 00 00 75 06" }, Register::EAX, Register::EDX },
            { { 0x001ACEF4, "0F BE 42 29 8B 4F 08 3B 81 04 1F 00 00" }, Register::EDX, Register::EAX }
        };

        /// The formation has collected its inline candidates and is about to rank them.
        constexpr CodeSite Arrange = { 0x0018FCE1, "85 DB 89 5C 24 14 7E 15 8D 44 24 38 8B CB" };
        /// No inline neighbour passed the team and current-target checks.
        constexpr CodeSite Nearby = { 0x001AB687, "5F 5E C3 69 C9 E0 1F 00 00 8D 84 11 00 2B 00 00" };

        /// One of sixteen stack temporaries in the native formation builder.
        struct Candidate
        {
            GPointer<AIBrain> Brain;    ///< Controller being ordered.
            GPointer<Character> Anchor; ///< Written by the title after sorting.
            std::int32_t Priority;      ///< Previous rank when no explicit placement was supplied.
            std::int32_t Rank;          ///< Low byte begins at -1.
            black::Vector4 Offset;      ///< Local coordinates before assignment.
        };

        static_assert(sizeof(Candidate) == 0x20);

        /// Caller frame at 0x18FC10.
        struct FormationCall
        {
            Padding<8> Unknown0;       ///< EBP and return address.
            GPointer<Formation> Group; ///< First argument.
        };

        /// Native sorting workspace after register saves.
        struct Workspace
        {
            Padding<0x30> Unknown0;                            ///< Local counters and temporary vectors.
            std::array<Candidate, ActorPage::Size> Candidates; ///< Fixed native limit.
        };

        /// @param cpu EBX has the count already collected and EDX holds the largest priority.
        /// @param pages Additional controllers whose membership cannot be kept in a word.
        void Append(InstructionContext& cpu, const std::vector<ActorFactory>& pages)
        {
            if (pages.empty())
                return;
            const auto group = GPointer<FormationCall>(cpu.GetRegister(Register::EBP))->Group;
            auto& items = GPointer<Workspace>(cpu.GetRegister(Register::ESP))->Candidates;
            auto& count = cpu.GetRegister(Register::EBX);
            auto& priority = cpu.GetRegister(Register::EDX);
            // Two formations index fixed tables by rank, including a possible player at rank zero.
            const auto limit = group->Shape == 2 || group->Shape == 3 ? 4u - (group->Leader && group->Leader->Type == Character::Player) : ActorPage::Size;
            for (const auto& page : pages)
                for (auto& brain : page.GetPage()->Brains)
                {
                    if (count >= limit)
                        return;
                    auto& member = brain.Member;
                    if (!brain.InUse || !brain.Body || member.Group != group)
                        continue;
                    const auto order = member.Priority >= 0 ? member.Priority : member.Rank;
                    items[count++] = { GPointer<AIBrain>::Of(&brain), nullptr, order, -1, member.Offset };
                    priority = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(priority), order));
                }
        }

        /// @param cpu The inline neighbour search did not find an ally with a selected target.
        /// @param pages Additional actors tested against the same 10 m radius as 0x1C4440.
        void Share(InstructionContext& cpu, const std::vector<ActorFactory>& pages)
        {
            if (pages.empty())
                return;
            const auto listener = GPointer<AIBrain>(cpu.GetRegister(Register::ESI));
            const auto from = listener->Body;
            if (!from)
                return;
            for (const auto& page : pages)
                for (auto& brain : page.GetPage()->Brains)
                {
                    if (!brain.InUse || !brain.Body || brain.Selected < 0 || brain.Body->Group != from->Group || brain.Body == from)
                        continue;
                    const auto& a = brain.Body->Position;
                    const auto& b = from->Position;
                    const auto dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
                    if (dx * dx + dy * dy + dz * dz < 100.f)
                    {
                        cpu.GetRegister(Register::EAX) = GPointer<AIBrain>::Of(&brain).GetAddress();
                        cpu.ContinueAt(Nearby.Address + 0x19);
                        return;
                    }
                }
        }
    }

    bool ActorOrders::Available()
    {
        constexpr std::array Sites = { Arrange, Nearby, Assign };
        const game::CodeSearch code(*GetRunner().Machine);
        for (const auto& read : Readers)
            if (!game::Present(code, "actor order owner", std::span(&read.Site, 1)))
                return false;
        if (!game::Present(code, "actor orders", Sites))
            return false;
        for (const auto& change : Changes)
            if (!game::Present(code, "actor membership", std::span(&change.Site, 1)))
                return false;
        return true;
    }

    void ActorOrders::Install(HookGroup& hooks, const std::vector<ActorFactory>& pages)
    {
        hooks.HookInstruction(Assign.Address, [&pages](InstructionContext& cpu)
        {
            if (pages.empty())
                return;
            const auto brain = GPointer<AIBrain>(cpu.GetRegister(Register::ECX));
            if (brain->Index < Assignment::Extended)
                return;
            const auto order = GPointer<Assignment>(cpu.GetRegister(Register::EAX));
            order->Index = static_cast<std::uint16_t>(brain->Index);
            order->Owner = Assignment::Extended;
            cpu.ContinueAt(Assign.Address + 3);
        });
        for (const auto& read : Readers)
            hooks.HookInstruction(read.Site.Address, [read, &pages](InstructionContext& cpu)
            {
                if (pages.empty())
                    return;
                const auto order = GPointer<Assignment>(cpu.GetRegister(read.Order));
                if (order->Owner == Assignment::Extended)
                {
                    cpu.GetRegister(read.Result) = order->Index;
                    cpu.ContinueAt(read.Site.Address + 4);
                }
            });
        for (const auto& change : Changes)
            hooks.HookInstruction(change.Site.Address, [change, &pages](InstructionContext& cpu)
            {
                const auto index = cpu.GetRegister(Register::ECX);
                if (index < ActorPage::Size || pages.empty())
                    return;
                cpu.GetRegister(change.Bit) = 0;
                if (change.Group == Register::ESP)
                    return;
                auto* manager = AIManager::Get();
                if (!manager)
                    return;
                auto* brain = ActorCapacity::Find(*manager, index);
                if (!brain)
                    return;
                const auto group = GPointer<Formation>(cpu.GetRegister(change.Group));
                if (change.Joining)
                    brain->Member.Group = group;
                else if (brain->Member.Group == group)
                {
                    brain->Member.Group = nullptr;
                    brain->Member.Anchor = nullptr;
                }
            });
        hooks.HookInstruction(Arrange.Address, [&pages](InstructionContext& cpu)
        {
            Append(cpu, pages);
        });
        hooks.HookInstruction(Nearby.Address, [&pages](InstructionContext& cpu)
        {
            Share(cpu, pages);
        });
    }
}
