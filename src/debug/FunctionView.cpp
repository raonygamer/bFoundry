#include <foundry/debug/FunctionView.hpp>

#include <Zydis/Zydis.h>

#include <algorithm>
#include <format>
#include <set>

namespace foundry::debug
{
    namespace
    {
        using bjit::guest::Address;
        constexpr std::size_t MaxRows = 2048;     ///< Maximum guest instructions per inspection.
        constexpr std::size_t MaxEmissions = 128; ///< Bounds an explicit request to compile complex control flow.

        /// One formatter reused for a complete disassembly.
        struct Decoder
        {
            ZydisDecoder Instructions; ///< i386 or AMD64 decoder.
            ZydisFormatter Formatter;  ///< Intel syntax formatter.

            /// @param host Select AMD64 instead of the guest's i386.
            explicit Decoder(bool host)
            {
                ZydisDecoderInit(&Instructions, host ? ZYDIS_MACHINE_MODE_LONG_64 : ZYDIS_MACHINE_MODE_LEGACY_32, host ? ZYDIS_STACK_WIDTH_64 : ZYDIS_STACK_WIDTH_32);
                ZydisFormatterInit(&Formatter, ZYDIS_FORMATTER_STYLE_INTEL);
            }

            /// @param address Address for relative operands.
            /// @param instruction Decoded instruction.
            /// @param operands Decoded operands.
            /// @return Formatted mnemonic and operands.
            std::string Format(std::uintptr_t address, const ZydisDecodedInstruction& instruction, const ZydisDecodedOperand* operands) const
            {
                char text[256];
                if (ZYAN_SUCCESS(ZydisFormatterFormatInstruction(&Formatter, &instruction, operands, instruction.operand_count_visible, text, sizeof(text), address, nullptr)))
                {
                    return text;
                }
                return "?";
            }
        };

        /// @param change Cached emission decision.
        /// @return Layer and its human-readable description.
        CodeAnnotation Describe(const bjit::guest::TranslationChange& change)
        {
            using enum bjit::guest::TranslationStage;
            switch (change.Stage)
            {
            case Binding:
                return { "BIND", "Host dispatch" };
            case Hook:
                return { "HOOK", "Instruction callback" };
            case Watch:
                return { "WATCH", "Patch point" };
            case Rule:
                return { "RULE", change.Detail };
            case T1:
                return { "T1", change.Detail };
            case StackMerge:
                return { "T2", std::format("Merge ESP {:08X}-{:08X}", change.First, change.Last) };
            case Stash:
                return { "T2", "Keep store in XMM" };
            case Rebuild:
                return { "T2", "Rebuild load from stored lanes" };
            case Convert:
                return { "T2", "Convert in private XMM" };
            }
            return {};
        }

        /// @param block Translation whose bytes to decode.
        /// @param first First byte offset.
        /// @param end Exclusive end offset.
        /// @return The corresponding AMD64 instructions.
        std::vector<HostLine> Disassemble(const bjit::guest::TranslationView& block, std::size_t first, std::size_t end)
        {
            static const Decoder Host(true);
            std::vector<HostLine> result;
            while (first < end && end <= block.Code.size())
            {
                ZydisDecodedInstruction instruction;
                ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT];
                const auto address = block.Host + first;
                if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&Host.Instructions, block.Code.data() + first, end - first, &instruction, operands)))
                {
                    result.push_back({ address, std::format("db {:02X}", block.Code[first++]) });
                    continue;
                }
                result.push_back({ address, Host.Format(address, instruction, operands) });
                first += instruction.length;
            }
            return result;
        }
    }

    void FunctionView::Walk(const FunctionIndex& index, Address entry)
    {
        const Decoder guest(false);
        std::vector<Address> pending = { entry };
        std::set<Address> seen;
        while (!pending.empty())
        {
            auto at = pending.back();
            pending.pop_back();
            while (seen.insert(at).second)
            {
                if (Lines.size() == MaxRows)
                {
                    Limited = true;
                    pending.clear();
                    break;
                }
                const auto code = index.Code(at);
                ZydisDecodedInstruction instruction;
                ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT];
                if (code.empty() || !ZYAN_SUCCESS(ZydisDecoderDecodeFull(&guest.Instructions, code.data(), code.size(), &instruction, operands)))
                {
                    break;
                }
                auto& row = Lines.emplace_back();
                row.Address = at;
                row.Text = guest.Format(at, instruction, operands);
                for (const auto byte : code.first(instruction.length))
                {
                    std::format_to(std::back_inserter(row.Bytes), "{:02X} ", std::to_integer<unsigned>(byte));
                }
                row.Bytes.pop_back();
                const auto category = instruction.meta.category;
                const bool jump = category == ZYDIS_CATEGORY_COND_BR || category == ZYDIS_CATEGORY_UNCOND_BR;
                if (jump || category == ZYDIS_CATEGORY_CALL)
                {
                    ZyanU64 target = 0;
                    if (operands[0].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ZYAN_SUCCESS(ZydisCalcAbsoluteAddress(&instruction, operands, at, &target)))
                    {
                        row.Target = static_cast<Address>(target);
                        if (jump && !index.IsEntry(row.Target))
                        {
                            pending.push_back(row.Target);
                        }
                        if (!index.Name(row.Target).empty())
                        {
                            row.Text += std::format("  <{}>", index.Name(row.Target));
                        }
                    }
                    else if (jump)
                    {
                        Indirect = true;
                    }
                }
                if (category == ZYDIS_CATEGORY_UNCOND_BR || category == ZYDIS_CATEGORY_RET || category == ZYDIS_CATEGORY_INTERRUPT || category == ZYDIS_CATEGORY_SYSTEM || at > UINT32_MAX - instruction.length)
                {
                    break;
                }
                at += instruction.length;
            }
        }
        std::ranges::sort(Lines, {}, &GuestLine::Address);
        if (Lines.empty() || !seen.contains(entry) || !std::ranges::binary_search(Lines, entry, {}, &GuestLine::Address))
        {
            Error = "No executable instruction at this address.";
        }
    }

    void FunctionView::Link(const bjit::guest::TranslationView& block, Address entry, bool bypass)
    {
        for (std::size_t i = 0; i < block.Instructions.size(); ++i)
        {
            const auto [offset, address] = block.Instructions[i];
            auto row = std::ranges::lower_bound(Lines, address, {}, &GuestLine::Address);
            if (row == Lines.end() || row->Address != address)
            {
                continue;
            }
            const auto end = i + 1 == block.Instructions.size() ? block.Code.size() : block.Instructions[i + 1].first;
            row->Host = Disassemble(block, offset, end);
            Address last = address;
            for (const auto& change : block.Changes)
            {
                if (change.Stage == bjit::guest::TranslationStage::Rule && change.First == address)
                {
                    last = change.Last;
                }
            }
            for (; row != Lines.end() && row->Address <= last; ++row)
            {
                row->Block = entry;
                row->Owner = address;
                row->Bypass = bypass;
                row->T1 = block.T1;
                row->T2 = block.T2;
                row->Debug = block.Debug;
                row->Notes.clear();
                for (const auto& change : block.Changes)
                {
                    if (change.First <= row->Address && row->Address <= change.Last)
                    {
                        row->Notes.push_back(Describe(change));
                    }
                }
            }
        }
    }

    FunctionView::FunctionView(bjit::guest::Machine& machine, const FunctionIndex& index, Address entry, Action action, bool original)
    {
        Walk(index, entry);
        if (!Error.empty())
        {
            return;
        }
        if (action != Action::Inspect && Limited)
        {
            Error = "Inspection limit reached. Select a smaller region.";
            return;
        }
        if (action == Action::Invalidate)
        {
            std::vector<Address> entries;
            entries.reserve(Lines.size());
            for (const auto& row : Lines)
            {
                entries.push_back(row.Address);
            }
            Changed = machine.RetireBlocks(entries);
        }

        // Prefer a translation starting at this instruction over an overlapping block.
        // Entering at a byte hit can land in an existing translation.
        if (action == Action::Inspect && !machine.GetTranslationAt(entry))
        {
            const auto blocks = machine.GetTranslations();
            auto it = std::ranges::lower_bound(blocks, entry, {}, &bjit::guest::Translation::Entry);
            while (it != blocks.begin())
            {
                --it;
                if (entry - it->Entry > 1024)
                {
                    break;
                }
                if (const auto candidate = machine.InspectTranslation(it->Entry, it->Bypass))
                {
                    if (std::ranges::any_of(candidate->Instructions, [entry](const auto& item)
                    {
                        return item.second == entry;
                    }))
                    {
                        Link(*candidate, it->Entry, it->Bypass);
                        break;
                    }
                }
            }
        }
        for (const auto& row : Lines)
        {
            auto block = machine.InspectTranslation(row.Address, original);
            const bool bypass = block.has_value() && original;
            if (!block && original)
            {
                block = machine.InspectTranslation(row.Address);
            }
            if (!block && !row.Block && action == Action::Emit)
            {
                if (Changed == MaxEmissions)
                {
                    Error = "Emission limit reached. Refresh before continuing.";
                    break;
                }
                const auto result = machine.EmitBlock(row.Address);
                if (!result)
                {
                    Error = result.error().Message;
                    break;
                }
                ++Changed;
                block = machine.InspectTranslation(row.Address);
            }
            if (block)
            {
                Link(*block, row.Address, bypass);
                if (action == Action::Emit && row.Address == entry && !block->Changes.empty() && block->Changes.front().Stage == bjit::guest::TranslationStage::Binding)
                {
                    break;
                }
            }
        }
        for (const auto& hook : machine.GetHookManager().GetHooks())
        {
            const auto found = std::ranges::lower_bound(Lines, hook.Address, {}, &GuestLine::Address);
            if (found != Lines.end() && found->Address == hook.Address)
            {
                found->Notes.push_back({ "HOOK", std::format("{} #{} {}", hook.Instruction ? "Instruction" : "Function", std::to_underlying(hook.ID), hook.Enabled ? "on" : "off") });
            }
        }
    }
}
