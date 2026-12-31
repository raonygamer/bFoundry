#include <foundry/fixes/detail/ActorScans.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/fixes/ActorCapacity.hpp>
#include <foundry/fixes/detail/ActorFactory.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AIBrain;
        using black::AIManager;
        using game::CodeSite;

        /// Loop count used by the three passes that keep their counter on the stack.
        struct ScanFrame
        {
            Padding<0x14> Unknown0;  ///< Pass-specific locals.
            std::uint32_t Remaining; ///< Decremented once for each controller.
        };

        /// The cursor is a pointer to a field. At the end of each bank it is one
        /// whole controller stride past that field in the bank's final record.
        struct FieldScan
        {
            CodeSite Body;        ///< First instruction of the loop body.
            CodeSite Exit;        ///< First instruction after the last native iteration.
            Register Cursor;      ///< Register advancing by sizeof(AIBrain).
            Register Count;       ///< Down counter, or ESP for the word at ESP + 0x14.
            std::uint32_t Offset; ///< Field relative to one controller.
        };

        /// Only loops whose local storage and consumers can accept more inputs.
        /// The hearing passes use Body at +0x8C. Spent controllers keep going
        /// through the same native InUse tests as the original sixteen.
        constexpr FieldScan Fields[] = {
            { { 0x00183182, "33 C0 39 14 C1 74 08 40 83 F8 04 7C F5" }, { 0x001831A1, "5E C3 CC CC" }, Register::ECX, Register::ESI, 0xCD0 },
            { { 0x0018B5B2, "8D 86 EC F2 FF FF 3B C5 74 5B 8A 86 74 F3" }, { 0x0018B628, "33 D2 8D 9B 00 00 00 00 8B 0C D3 85 C9 74" }, Register::ESI, Register::ESP, 0xD14 },
            { { 0x0018C986, "8A 48 F8 84 C9 74 5C 8B 8A 90 00 00 00 3B 08 75" }, { 0x0018C9F1, "8B 46 0C 5F 5B 8B E5 5D C3" }, Register::EAX, Register::EDI, 0x90 },
            { { 0x00190D32, "8A 91 E0 F3 FF FF 84 D2 74 5F 8B 11 83 FA" }, { 0x00190DA4, "5E 8B E5 5D C3" }, Register::ECX, Register::ESI, 0xCA8 },
            { { 0x00197F90, "8A 86 88 00 00 00 84 C0 74 0B 8B CB" }, { 0x00197FAE, "5F 5E 5D 5B C2 08 00" }, Register::ESI, Register::EDI, 0 },
            { { 0x00197FD4, "8A 86 88 00 00 00 84 C0 74 07 8B C3 E8" }, { 0x00197FEE, "5F 5E 5B C2 04 00" }, Register::ESI, Register::EDI, 0 },
            { { 0x00198020, "8A 86 88 F9 FF FF 84 C0 74 09 8B 44 24 14" }, { 0x0019803C, "5F 5E 5D 5B C2 08 00" }, Register::ESI, Register::EBP, 0x700 },
            { { 0x001A2248, "8A 46 FC 84 C0 74 51 8B 06 3B C7 74 4B 0F 28" }, { 0x001A22A9, "5E 5B 8B E5 5D C3" }, Register::ESI, Register::EBX, offsetof(AIBrain, Body) },
            { { 0x001A22D0, "8A 46 FC 84 C0 74 4C 8B 06 0F 28 0F" }, { 0x001A232C, "5E 5B 8B E5 5D C2 04 00" }, Register::ESI, Register::EBX, offsetof(AIBrain, Body) },
            { { 0x001ABD48, "38 9E 08 F8 FF FF 74 46 E8" }, { 0x001ABDA7, "8B 8D 40 2C 02 00 89 59 1C 8B 95 44 2C 02" }, Register::ESI, Register::ESP, 0x880 },
            { { 0x001AE870, "8A 43 FC 84 C0 74 35 8B 03 85 C0 74 2F" }, { 0x001AE8BD, "5F 5E 5D 5B C2 04 00" }, Register::EBX, Register::ESP, offsetof(AIBrain, Body) },
            { { 0x001B35C0, "8A 86 88 00 00 00 84 C0 74 06 8B 16 8B CE FF 12" }, { 0x001B35D9, "8B 8B 40 0A 00 00 85 C9 7E 10 8B 83 44 0A" }, Register::ESI, Register::EDI, 0 },
        };

        /// Scripts and target removal use a byte offset from the start of the first bank.
        struct RelativeScan
        {
            CodeSite Body;   ///< First test of the selected controller.
            CodeSite Exit;   ///< Continuation at the end of the bank.
            Register Cursor; ///< Byte offset from the original brain table.
        };

        /// Clear targets and notify actors, including those created from a later bank.
        constexpr RelativeScan Relative[] = {
            { { 0x001AB930, "8A 8C 06 88 2B 00 00 84 C9 74 14 8D" }, { 0x001AB95D, "8B 54 24 08 8D 0C 7F 8D 04 8A 8B 48 08 85 C9" }, Register::ESI },
            { { 0x001AD060, "8A 8C 06 88 2B 00 00 84 C9 74 20 8B 53 08 8D 8C" }, { 0x001AD099, "5F 5E C3 CC" }, Register::ESI },
            { { 0x001AD140, "8A 8C 06 88 2B 00 00 84 C9 74 21 8B 57 08 8D 8C" }, { 0x001AD17A, "5E C3 CC CC" }, Register::ESI },
            { { 0x001ADD00, "A1 ? ? ? ? 8A 8C 07 88 2B 00 00 84 C9 74" }, { 0x001ADD5B, "5F 5E 5B 8B E5 5D C2 08 00" }, Register::EDI },
            { { 0x001B3D60, "8B 15 ? ? ? ? 8D 84 16 00 2B 00 00 85" }, { 0x001B3D94, "5E 5B C2 04 00" }, Register::ESI },
        };

        /// At most sixteen candidates fit between ESP + 0x18 and the saved registers.
        constexpr CodeSite Candidate = { 0x0018B60A, "89 7C 84 18 40 89 44 24 60 8B 7C 24 60 8B 44 24 14" };
        /// Finish selecting the four local neighbours without adding a seventeenth candidate.
        constexpr CodeSite Counted = { 0x0018B613, "8B 7C 24 60 8B 44 24 14 81 C6 E0 1F 00 00 48 89 44" };
        /// Per-frame behaviour update using a rotating index at AIManager + 0xA1C.
        constexpr CodeSite Select = { 0x001ADDFE, "8A 94 08 88 2B 00 00 8D 84 08 00 2B 00 00" };
        /// EDX holds the new index before the original & 15.
        constexpr CodeSite Wrap = { 0x001ADE54, "81 E2 0F 00 00 80 79 05 4A 83 CA F0 42 89" };
        /// Publish the next controller after accounting for additional pages.
        constexpr CodeSite Save = { 0x001ADE61, "89 17 C3 CC CC CC" };
        /// BL is local to a sixteen-controller danger check.
        constexpr CodeSite Danger = { 0x001C47F0, "0F BE C3 69 C0 E0 1F 00 00 8A 8C 30 88 2B 00" };
        /// Advance only if the current page reported no threat.
        constexpr CodeSite Safe = { 0x001C4849, "5E 5D 5B C2 04 00 5E C6" };

        /// @param manager Native AI owner.
        /// @return Address of the first controller.
        std::uint32_t Base(AIManager& manager) noexcept
        {
            return GPointer<AIBrain>::Of(manager.Brains.data()).GetAddress();
        }

        /// @param manager Native AI owner.
        /// @param cursor First unvisited controller address.
        /// @param relative Relative loops compare against the original byte length on every iteration.
        /// @return First unvisited record, crossing a page boundary if needed. Ignore early
        ///         exits that reached the same epilogue without visiting a bank.
        std::uint32_t Next(AIManager& manager, std::uint32_t cursor, bool relative = false) noexcept
        {
            const auto capacity = ActorCapacity::GetCapacity(manager);
            if (capacity <= ActorPage::Size)
                return 0;
            constexpr auto Bytes = sizeof(manager.Brains);
            auto last = Base(manager) + Bytes;
            for (std::uint32_t first = ActorPage::Size; first < capacity; first += ActorPage::Size)
            {
                const auto page = GPointer<AIBrain>::Of(ActorCapacity::Find(manager, first)).GetAddress();
                if (cursor == last)
                    return page;
                last = page + Bytes;
                if (relative && cursor >= page && cursor < last)
                    return cursor;
            }
            return 0;
        }
    }

    bool ActorScans::Available()
    {
        const game::CodeSearch code(*GetRunner().Machine);
        for (const auto& scan : Fields)
            if (!game::Present(code, "actor scan", std::array{ scan.Body, scan.Exit }))
                return false;
        for (const auto& scan : Relative)
            if (!game::Present(code, "actor notification", std::array{ scan.Body, scan.Exit }))
                return false;
        return game::Present(code, "actor scheduling", std::array{ Candidate, Counted, Select, Wrap, Save, Danger, Safe });
    }

    void ActorScans::Install(HookGroup& hooks)
    {
        for (const auto& scan : Fields)
            hooks.HookInstruction(scan.Exit.Address, [scan](InstructionContext& cpu)
            {
                auto* manager = AIManager::Get();
                if (!manager)
                    return;
                auto& cursor = cpu.GetRegister(scan.Cursor);
                const auto next = Next(*manager, cursor - scan.Offset);
                if (!next)
                    return;
                if (scan.Count == Register::ESP)
                    GPointer<ScanFrame>(cpu.GetRegister(Register::ESP))->Remaining = ActorPage::Size;
                else
                    cpu.GetRegister(scan.Count) = ActorPage::Size;
                cursor = next + scan.Offset;
                cpu.ContinueAt(scan.Body.Address);
            });
        for (const auto& scan : Relative)
            hooks.HookInstruction(scan.Exit.Address, [scan](InstructionContext& cpu)
            {
                auto* manager = AIManager::Get();
                if (!manager)
                    return;
                auto& cursor = cpu.GetRegister(scan.Cursor);
                const auto base = Base(*manager);
                if (const auto next = Next(*manager, base + cursor, true))
                {
                    cursor = next - base;
                    cpu.ContinueAt(scan.Body.Address);
                }
            });
        hooks.HookInstruction(Candidate.Address, [](InstructionContext& cpu)
        {
            if (cpu.GetRegister(Register::EAX) >= ActorPage::Size)
                cpu.ContinueAt(Counted.Address);
        });
        hooks.HookInstruction(Select.Address, [](InstructionContext& cpu)
        {
            auto& bytes = cpu.GetRegister(Register::EAX);
            if (bytes >= sizeof(AIManager::Brains))
            {
                auto& manager = *AIManager::Get();
                auto* brain = ActorCapacity::Find(manager, bytes / sizeof(AIBrain));
                bytes = brain ? GPointer<AIBrain>::Of(brain).GetAddress() - Base(manager) : 0;
            }
        });
        hooks.HookInstruction(Wrap.Address, [](InstructionContext& cpu)
        {
            auto& index = cpu.GetRegister(Register::EDX);
            if (index >= ActorCapacity::GetCapacity(*AIManager::Get()))
                index = 0;
            cpu.ContinueAt(Save.Address);
        });
        hooks.HookInstruction(Safe.Address, [](InstructionContext& cpu)
        {
            auto& base = cpu.GetRegister(Register::ESI);
            constexpr auto Offset = static_cast<std::uint32_t>(offsetof(AIManager, Brains));
            if (const auto next = Next(*AIManager::Get(), base + Offset + sizeof(AIManager::Brains)))
            {
                base = next - Offset;
                cpu.GetRegister(Register::EBX) &= ~0xFFu;
                cpu.ContinueAt(Danger.Address);
            }
        });
    }
}
