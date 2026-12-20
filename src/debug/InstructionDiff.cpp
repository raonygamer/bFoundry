#include <foundry/debug/FunctionView.hpp>

#include <algorithm>
#include <cstdint>

namespace foundry::debug
{
    namespace
    {
        /// Align identical instructions, so inserting one operation does not colour the rest of a run.
        ///
        /// @param before Plain host lowering.
        /// @param after Actual cached output.
        /// @param stage Layer responsible for changed instructions.
        /// @param lines Destination for the ordered edits.
        void Align(std::span<const HostLine> before, std::span<const HostLine> after, std::string_view stage, std::vector<InstructionDelta>& lines)
        {
            // Bound comparison work for arbitrary mod-generated sequences. Large replacements
            // are still shown in full as one removal and one insertion.
            constexpr std::size_t MaxCells = 65536;
            const auto width = after.size() + 1;
            std::vector<std::uint16_t> common;
            if (before.size() + 1 <= MaxCells / width)
            {
                common.resize((before.size() + 1) * width);
                for (auto i = before.size(); i-- > 0;)
                {
                    for (auto j = after.size(); j-- > 0;)
                    {
                        const auto at = i * width + j;
                        common[at] = before[i].Text == after[j].Text ? static_cast<std::uint16_t>(1 + common[at + width + 1]) : std::max(common[at + 1], common[at + width]);
                    }
                }
            }
            std::size_t i = 0;
            std::size_t j = 0;
            while (i < before.size() || j < after.size())
            {
                const auto at = i * width + j;
                if (i < before.size() && j < after.size() && before[i].Text == after[j].Text)
                {
                    lines.push_back({ FunctionView::HostName, ' ', after[j].Address, after[j].Text });
                    ++i;
                    ++j;
                }
                else if (i < before.size() && (j == after.size() || common.empty() || common[at + width] >= common[at + 1]))
                {
                    lines.push_back({ stage, '-', 0, before[i].Text });
                    ++i;
                }
                else
                {
                    lines.push_back({ stage, '+', after[j].Address, after[j].Text });
                    ++j;
                }
            }
        }
    }

    BlockDiff FunctionView::Compare(const bjit::guest::Machine& machine, const GuestLine& row) const
    {
        BlockDiff result;
        if (!row.Block || (!row.Debug && std::ranges::none_of(Lines, [&row](const GuestLine& candidate)
        {
            return candidate.HostStart == row.HostStart && !candidate.Notes.empty();
        })))
        {
            return result;
        }
        bjit::guest::TranslationView plain = {};
        const auto cached = machine.InspectTranslation(row.Block, row.Bypass, &plain);
        if (!cached || cached->Host != row.HostStart)
        {
            result.Error = "Translation changed. Refresh to compare.";
            return result;
        }
        if (plain.Instructions.empty())
        {
            result.Error = "Plain lowering unavailable.";
            return result;
        }
        for (const auto& [offset, address] : cached->Instructions)
        {
            const auto it = std::ranges::lower_bound(Lines, address, {}, &GuestLine::Address);
            if (it == Lines.end() || it->Address != address || it->HostStart != row.HostStart || (it->Notes.empty() && !it->Debug))
            {
                continue;
            }

            using enum bjit::guest::TranslationStage;
            std::vector<InstructionDelta> lines;
            std::span<const HostLine> after = it->Host;
            auto last = address;
            std::string_view stage;
            auto prefix = cached->Host + offset;
            for (const auto& change : cached->Changes)
            {
                if (address < change.First || address > change.Last)
                {
                    continue;
                }
                if (change.Stage == T1)
                {
                    if (!change.Detail.empty())
                    {
                        lines.push_back({ "T1", '-', 0, it->Text });
                        lines.push_back({ "T1", '+', 0, change.Detail });
                    }
                }
                else if (change.Stage == Hook || change.Stage == Watch || change.Stage == Probe)
                {
                    std::string_view kind = "PROBE";
                    if (change.Stage == Hook)
                        kind = "HOOK";
                    else if (change.Stage == Watch)
                        kind = "WATCH";
                    prefix += change.HostBytes;
                    while (!after.empty() && after.front().Address < prefix)
                    {
                        lines.push_back({ kind, '+', after.front().Address, after.front().Text });
                        after = after.subspan(1);
                    }
                }
                else if (change.Stage == Rule)
                {
                    stage = "RULE";
                    last = change.Last;
                }
                else if (change.Stage == Binding)
                {
                    stage = "BIND";
                }
                else
                {
                    stage = "T2";
                }
            }
            if (stage.empty())
            {
                if (lines.empty())
                    continue;
                for (const auto& host : after)
                    lines.push_back({ FunctionView::HostName, ' ', host.Address, host.Text });
            }
            else
            {
                // A rule can consume many guest rows. Compare its one output against the
                // complete original range, stopping at the following instruction.
                const auto start = std::ranges::find_if(plain.Instructions, [address](const auto& item)
                {
                    return item.second == address;
                });
                if (start == plain.Instructions.end())
                    continue;
                const auto end = std::find_if(start, plain.Instructions.end(), [last](const auto& item)
                {
                    return item.second > last;
                });
                const auto before = Disassemble(plain, start->first, end == plain.Instructions.end() ? plain.Code.size() : end->first);
                Align(before, after, stage, lines);
            }
            result.Rows.emplace(address, std::move(lines));
        }
        return result;
    }
}
