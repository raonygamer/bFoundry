#include <foundry/debug/http/Command.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/ui/options/GameOptions.hpp>
#include <foundry/ui/options/OptionNavigator.hpp>

#include <stdexcept>

namespace foundry::debug::http
{
    namespace
    {
        using namespace ui::options;

        /// @param value JSON index.
        /// @param count Length of the addressed collection.
        /// @return A valid index in this frame's catalog.
        std::size_t Index(const JSON& value, std::size_t count)
        {
            if (!value.is_number_unsigned() || value.get<std::uint64_t>() >= count)
                throw std::invalid_argument("index");
            return value.get<std::size_t>();
        }

        /// @param row A setting or navigation item.
        /// @return Linked or secondary page reachable through this row.
        OptionPage* Child(const OptionRow& row)
        {
            return row.GetLinked() ? row.GetLinked() : row.GetDetails();
        }

        /// @param navigator Owns open and close callbacks for this interaction.
        /// @param menu Active front end.
        /// @param args Steps on a single page followed by an optional footer command.
        /// @return Number of successful steps and whether the whole interaction succeeded.
        JSON Change(OptionNavigator& navigator, OptionMenus menu, const JSON& args)
        {
            const auto* page = navigator.GetPage();
            if (!page)
                return { { "error", "page unavailable" } };
            const auto footer = args.value("command", "");
            if (!footer.empty() && footer != "apply" && footer != "defaults")
                throw std::invalid_argument("command");
            const auto edits = args.value("changes", JSON::array());
            if (!edits.is_array() || edits.size() > 32 || (edits.empty() && footer.empty()))
                throw std::invalid_argument("changes");
            for (const auto& edit : edits)
            {
                const auto& row = page->Rows[Index(edit.at("row"), page->Rows.size())];
                const auto& step = edit.at("direction");
                if (!row.IsVisible(menu) || row.GetLinked() || !step.is_number_integer() || (step != 0 && step != 1 && step != -1))
                    throw std::invalid_argument("direction");
            }
            std::size_t completed = 0;
            for (const auto& edit : edits)
            {
                if (navigator.GetPage() != page || !navigator.Change(edit.at("row").get<std::size_t>(), edit.at("direction").get<int>()))
                {
                    return { { "ok", false }, { "completed", completed } };
                }
                ++completed;
            }
            const bool ok = footer.empty() || navigator.Run(footer == "apply" ? OptionCommand::Apply : OptionCommand::Defaults);
            return { { "ok", ok }, { "completed", completed } };
        }
    }

    JSON Command::Options() const
    {
        auto& texts = Owner.GetTexts();
        auto& catalog = Owner.GetOptions();
        const auto entries = catalog.GetEntries();
        const auto* game = black::Game::Get();
        const auto menu = game && game->IsInMission() ? OptionMenus::Pause : OptionMenus::Title;
        const auto path = Arguments.value("path", JSON::array());
        const bool edit = Name == "option";
        if (!path.is_array() || path.size() > 16 || (edit && path.empty()))
            throw std::invalid_argument("path");
        if (path.empty())
        {
            auto roots = JSON::array();
            for (std::size_t i = 0; i < entries.size(); ++i)
            {
                if (!entries[i]->Rows.empty() && entries[i]->IsVisible(menu))
                    roots.push_back({ { "index", i }, { "id", catalog.GetID(*entries[i]) }, { "title", OptionCaption(entries[i]->Title) } });
            }
            return roots;
        }
        OptionNavigator navigator(catalog);
        auto* page = entries[Index(path.front(), entries.size())];
        if (page->Rows.empty() || !page->IsVisible(menu) || (edit && !navigator.Open(page)))
            return { { "error", "page unavailable" } };
        for (std::size_t i = 1; i < path.size(); ++i)
        {
            const auto& row = page->Rows[Index(path.at(i), page->Rows.size())];
            page = row.IsVisible(menu) && row.IsAvailable() ? Child(row) : nullptr;
            if (!page || !page->IsVisible(menu) || (edit && !navigator.Open(page)))
                return { { "error", "child unavailable" } };
        }
        if (edit)
            return Change(navigator, menu, Arguments);
        JSON result = { { "id", catalog.GetID(*page) }, { "title", OptionCaption(page->Title) }, { "rows", JSON::array() }, { "commands", JSON::array() } };
        for (std::size_t i = 0; i < page->Rows.size(); ++i)
        {
            const auto& row = page->Rows[i];
            if (!row.IsVisible(menu))
                continue;
            const bool available = row.IsAvailable();
            result["rows"].push_back({
                { "row", i },
                { "label", OptionCaption(row.GetLabel()) },
                { "available", available },
                { "step", row.CanStep() },
                { "child", Child(row) != nullptr },
                { "progress", row.Progress ? row.Progress() : -1.f },
                { "value", texts.Caption(row.GetValue(), true) },
            });
        }
        for (std::size_t i = 0; i < page->Actions.size(); ++i)
        {
            const auto& action = page->Actions[i];
            if (action.Run)
                result["commands"].push_back({ { "name", i == 0 ? "apply" : "defaults" }, { "available", !action.Enabled || action.Enabled() } });
        }
        return result;
    }
}
