#include <foundry/debug/http/Command.hpp>

#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/debug/FunctionView.hpp>

#include <algorithm>
#include <format>

namespace foundry::debug::http
{
    JSON Command::Functions() const
    {
        auto& machine = *GetRunner().Machine;
        const FunctionIndex index(machine, Owner.GetSymbols());
        const auto first = Arguments.contains("first") ? Number("first") : 0;
        JSON entries = JSON::array();
        if (Name == "functions")
        {
            std::string error;
            const auto query = Arguments.contains("query") && Arguments.at("query").is_number_unsigned() ? std::format("0x{:08X}", Number("query")) : Arguments.value("query", std::string{});
            const auto matches = index.Search(query, error);
            for (std::size_t i = first; i < matches.size() && entries.size() < 128; ++i)
            {
                const auto& item = matches[i];
                entries.push_back({ { "address", item.Address }, { "name", item.Name }, { "source", item.Source }, { "cached", item.Cached } });
            }
            JSON result = { { "entries", std::move(entries) }, { "total", matches.size() } };
            if (!error.empty())
            {
                result[matches.empty() ? "error" : "warning"] = error;
            }
            return result;
        }

        using Action = FunctionView::Action;
        Action action = Action::Inspect;
        if (Name == "emitfunction")
        {
            action = Action::Emit;
        }
        if (Name == "invalidatefunction")
        {
            action = Action::Invalidate;
        }
        const auto address = Number("address");
        const FunctionView view(machine, index, address, action, Arguments.value("original", false));
        if (!view.Error.empty())
        {
            return { { "error", view.Error }, { "changed", view.Changed } };
        }
        BlockDiff diff;
        if (Arguments.value("diff", false))
        {
            const auto focus = std::ranges::find(view.Lines, address, &GuestLine::Address);
            if (focus != view.Lines.end())
            {
                diff = view.Compare(machine, *focus);
            }
        }
        for (std::size_t i = first; i < view.Lines.size() && entries.size() < 64; ++i)
        {
            const auto& row = view.Lines[i];
            JSON notes = JSON::array();
            JSON host = JSON::array();
            for (const auto& note : row.Notes)
            {
                notes.push_back({ { "stage", note.Stage }, { "text", note.Text } });
            }
            for (const auto& line : row.Host)
            {
                host.push_back({ { "address", line.Address }, { "text", line.Text } });
            }
            entries.push_back({
                { "address", row.Address },
                { "bytes", row.Bytes },
                { "text", row.Text },
                { "target", row.Target },
                { "block", row.Block },
                { "owner", row.Owner },
                { "original", row.Bypass },
                { "debug", row.Debug },
                { "t1", row.T1 },
                { "t2", row.T2 },
                { "changes", std::move(notes) },
                { "host", std::move(host) },
            });
            if (const auto found = diff.Rows.find(row.Address); found != diff.Rows.end())
            {
                JSON edits = JSON::array();
                for (const auto& line : found->second)
                {
                    edits.push_back({ { "stage", line.Stage }, { "sign", std::string(1, line.Sign) }, { "host", line.Host }, { "text", line.Text } });
                }
                entries.back()["diff"] = std::move(edits);
            }
        }
        JSON result = {
            { "name", index.Name(address) },
            { "total", view.Lines.size() },
            { "changed", view.Changed },
            { "limited", view.Limited },
            { "indirect", view.Indirect },
            { "entries", std::move(entries) },
        };
        if (!diff.Error.empty())
            result["diff_error"] = diff.Error;
        return result;
    }
}
