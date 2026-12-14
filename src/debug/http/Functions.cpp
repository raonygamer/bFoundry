#include <foundry/debug/http/Command.hpp>

#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/debug/FunctionView.hpp>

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
            const auto matches = index.Search(Arguments.value("query", std::string{}), error);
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
        }
        return {
            { "name", index.Name(address) },
            { "total", view.Lines.size() },
            { "changed", view.Changed },
            { "limited", view.Limited },
            { "indirect", view.Indirect },
            { "entries", std::move(entries) },
        };
    }
}
