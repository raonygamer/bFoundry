#include <foundry/ui/options/OptionCatalog.hpp>

#include <foundry/ui/options/ModSettingsPage.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <algorithm>
#include <format>
#include <numeric>
#include <tuple>
#include <utility>

namespace foundry::ui::options
{
    namespace
    {
        /// Namespace for tab IDs followed by the mod ID and tab name.
        constexpr std::string_view ModTabPrefix = "mod-tab.";
    }

    OptionRow::OptionRow(std::string caption, Kind content) :
        label(std::move(caption)),
        kind(std::move(content))
    {
    }

    OptionRow OptionRow::Toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write)
    {
        return OptionRow(std::move(label), ToggleRow{ std::move(read), std::move(write) });
    }

    OptionRow OptionRow::Range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write)
    {
        return OptionRow(std::move(label), RangeRow{ least, std::max(least, most), std::max(step, 1), std::move(unit), std::move(read), std::move(write) });
    }

    OptionRow OptionRow::Choice(std::string label, std::vector<std::string> names, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write)
    {
        return OptionRow(std::move(label), ChoiceRow{ std::move(names), std::move(read), std::move(write) });
    }

    OptionRow OptionRow::Custom(std::string label, std::function<std::string()> value, std::function<bool(int)> step, std::function<bool()> press)
    {
        return OptionRow(std::move(label), CustomRow{ std::move(value), std::move(step), std::move(press) });
    }

    OptionRow OptionRow::Link(std::string label, std::shared_ptr<OptionPage> page)
    {
        return OptionRow(std::move(label), LinkRow{ std::move(page) });
    }

    OptionRow OptionRow::Action(std::string label, std::function<void()> run)
    {
        return OptionRow(std::move(label), ActionRow{ std::move(run) });
    }

    OptionPage* OptionRow::GetLinked() const noexcept
    {
        const auto* link = std::get_if<LinkRow>(&kind);
        return link ? link->Page.get() : nullptr;
    }

    bool OptionRow::IsVisible(OptionMenus menu) const noexcept
    {
        if (Menus != OptionMenus::Both && Menus != menu)
        {
            return false;
        }
        const auto* target = GetLinked();
        if (!target)
        {
            target = details.get();
        }
        return !target || target->Menus == OptionMenus::Both || target->Menus == menu;
    }

    bool OptionPage::IsVisible(OptionMenus menu) const noexcept
    {
        return (Menus == OptionMenus::Both || Menus == menu) && (Persistent || HasRows(menu));
    }

    bool OptionPage::HasRows(OptionMenus menu) const noexcept
    {
        const auto visible = [menu](const OptionRow& row)
        {
            return row.IsVisible(menu);
        };
        return std::ranges::any_of(Rows, [&](const OptionRow& row)
        {
            const OptionPage* const page = row.GetLinked();
            return visible(row) && (!page || std::ranges::any_of(page->Rows, visible));
        });
    }

    void OptionRow::SetAvailable(std::function<bool()> availability)
    {
        available = std::move(availability);
    }

    bool OptionRow::IsAvailable() const
    {
        return !available || available();
    }

    void OptionRow::SetDetails(std::shared_ptr<OptionPage> page)
    {
        details = std::move(page);
    }

    bool OptionRow::HasDetails() const noexcept
    {
        return details && !details->Rows.empty();
    }

    OptionPage* OptionRow::GetDetails() const
    {
        return HasDetails() && IsAvailable() ? details.get() : nullptr;
    }

    std::string OptionRow::GetValue() const
    {
        if (std::holds_alternative<LinkRow>(kind) || std::holds_alternative<ActionRow>(kind))
        {
            return {};
        }
        if (const auto* custom = std::get_if<CustomRow>(&kind))
        {
            return custom->Value ? custom->Value() : std::string();
        }
        if (const auto* toggle = std::get_if<ToggleRow>(&kind))
        {
            return toggle->Read() ? "foundry-i18n/on" : "foundry-i18n/off";
        }
        if (const auto* choice = std::get_if<ChoiceRow>(&kind))
        {
            const std::int32_t index = choice->Read();
            return index >= 0 && static_cast<std::size_t>(index) < choice->Names.size() ? choice->Names[static_cast<std::size_t>(index)] : std::string();
        }
        const auto& range = std::get<RangeRow>(kind);
        return std::to_string(range.Read()) + range.Unit;
    }

    bool OptionRow::CanStep() const noexcept
    {
        if (const auto* custom = std::get_if<CustomRow>(&kind))
        {
            return static_cast<bool>(custom->Step);
        }
        return !std::holds_alternative<LinkRow>(kind) && !std::holds_alternative<ActionRow>(kind);
    }

    bool OptionRow::Step(int direction)
    {
        if (std::holds_alternative<LinkRow>(kind) || std::holds_alternative<ActionRow>(kind))
        {
            return false;
        }
        if (auto* custom = std::get_if<CustomRow>(&kind))
        {
            return custom->Step && custom->Step(direction > 0 ? 1 : -1);
        }
        if (std::holds_alternative<ToggleRow>(kind))
        {
            return Press();
        }
        if (auto* choice = std::get_if<ChoiceRow>(&kind))
        {
            const auto count = static_cast<std::int32_t>(choice->Names.size());
            if (count < 2)
            {
                return false;
            }
            choice->Write(((choice->Read() + (direction > 0 ? 1 : -1)) % count + count) % count);
            return true;
        }
        auto& range = std::get<RangeRow>(kind);
        const std::int32_t current = range.Read();
        // To the next step's multiple from least, so that a value set outside the steps
        // joins them.
        const std::int32_t offset = current - range.Least;
        std::int32_t next = direction > 0 ? range.Least + (offset / range.Step + 1) * range.Step : range.Least + ((offset + range.Step - 1) / range.Step - 1) * range.Step;
        next = std::clamp(next, range.Least, range.Most);
        if (next == current)
        {
            return false;
        }
        range.Write(next);
        return true;
    }

    bool OptionRow::Press()
    {
        if (auto* action = std::get_if<ActionRow>(&kind))
        {
            if (action->Run)
            {
                action->Run();
            }
            return true;
        }
        if (std::holds_alternative<LinkRow>(kind))
        {
            return false;
        }
        if (auto* custom = std::get_if<CustomRow>(&kind))
        {
            return custom->Press && custom->Press();
        }
        if (auto* toggle = std::get_if<ToggleRow>(&kind))
        {
            toggle->Write(!toggle->Read());
            return true;
        }
        if (std::holds_alternative<ChoiceRow>(kind))
        {
            return Step(1);
        }
        return false;
    }

    void OptionPage::Add(OptionRow row, std::int32_t order)
    {
        row.order = order;
        const auto after = std::ranges::upper_bound(Rows, order, {}, &OptionRow::GetOrder);
        Rows.insert(after, std::move(row));
    }

    void OptionPage::Close()
    {
        // Save returns immediately for an unchanged file, including later rows from the same mod.
        for (const OptionRow& row : Rows)
        {
            if (row.contributor)
                row.contributor->file.Save();
        }
        if (Closed)
            Closed();
    }

    void OptionCatalog::RemoveRows(const ModSettingsPage& contributor)
    {
        for (NamedPage& named : pages)
        {
            if (std::erase_if(named.Page->Rows, [&](const OptionRow& row)
            {
                return row.contributor == &contributor;
            }))
                linked = false;
        }
    }

    OptionCatalog::NamedPage* OptionCatalog::Named(std::string_view id) noexcept
    {
        const auto found = std::ranges::find(pages, id, &NamedPage::ID);
        return found == pages.end() ? nullptr : &*found;
    }

    std::shared_ptr<OptionPage> OptionCatalog::Page(std::string_view id, std::string title, std::int32_t order)
    {
        linked = false;
        if (NamedPage* const existing = Named(id))
        {
            existing->Page->Order = std::min(existing->Page->Order, order);
            return existing->Page;
        }
        auto made = std::make_shared<OptionPage>();
        made->Title = std::move(title);
        made->Order = order;
        pages.push_back({ std::string(id), made });
        return made;
    }

    void OptionCatalog::Branch(std::string_view parent, std::string_view child, std::string label, std::int32_t order)
    {
        linked = false;
        for (PageBranch& registered : branches)
        {
            if (registered.Parent == parent && registered.Child == child)
            {
                if (order < registered.Order)
                {
                    registered.Order = order;
                    registered.Label = std::move(label);
                }
                return;
            }
        }
        branches.push_back({ std::string(parent), std::string(child), std::move(label), order });
    }

    std::shared_ptr<OptionPage> OptionCatalog::ModTab(std::string_view mod, std::string_view tab, std::string title, std::int32_t order)
    {
        Page(pages::ModSettings.ID, std::string(pages::ModSettings.Title), pages::ModSettings.Order)->Persistent = true;
        const std::string id = std::format("{}{}.{}", ModTabPrefix, mod, tab);
        const bool made = Named(id) == nullptr;
        std::shared_ptr<OptionPage> shown = Page(id, title, order);
        if (made)
        {
            shown->Persistent = true;
            Branch(pages::ModSettings.ID, id, std::move(title), order);
        }
        return shown;
    }

    void OptionCatalog::RemoveModTabs(std::string_view mod)
    {
        const std::string prefix = std::format("{}{}.", ModTabPrefix, mod);
        const auto ofMod = [&prefix](std::string_view id)
        {
            return id.starts_with(prefix);
        };
        std::vector<const OptionPage*> removed;
        for (const NamedPage& named : pages)
        {
            if (ofMod(named.ID))
            {
                removed.push_back(named.Page.get());
            }
        }
        if (removed.empty())
        {
            return;
        }
        for (NamedPage& named : pages)
        {
            std::erase_if(named.Page->Rows, [&](const OptionRow& row)
            {
                return row.GetLinked() && std::ranges::contains(removed, row.GetLinked());
            });
        }
        std::erase_if(pages, [&](const NamedPage& named)
        {
            return ofMod(named.ID);
        });
        std::erase_if(branches, [&](const PageBranch& branch)
        {
            return ofMod(branch.Child);
        });
        linked = false;
    }

    std::string_view OptionCatalog::GetID(const OptionPage& page) const noexcept
    {
        for (const NamedPage& named : pages)
        {
            if (named.Page.get() == &page)
            {
                return named.ID;
            }
        }
        return {};
    }

    void OptionCatalog::Refresh()
    {
        const auto isBranch = [this](const OptionPage* page)
        {
            return std::ranges::any_of(branches, [&](const PageBranch& branch)
            {
                const NamedPage* const child = Named(branch.Child);
                return child && child->Page.get() == page;
            });
        };
        // Links made before are made again, as their pages may have filled since.
        for (NamedPage& named : pages)
        {
            std::erase_if(named.Page->Rows, [](const OptionRow& row)
            {
                return row.generated;
            });
        }
        // A page of links only shows once a page it links to has rows, which may itself be
        // one of links: as many passes as pages can nest.
        std::vector<bool> added(branches.size(), false);
        // Links of one order by their pages' ids, as mods' tabs are listed by the mods'.
        std::vector<std::size_t> sorted(branches.size());
        std::iota(sorted.begin(), sorted.end(), std::size_t(0));
        std::ranges::stable_sort(sorted, {}, [this](std::size_t index)
        {
            return std::tie(branches[index].Order, branches[index].Child);
        });
        for (bool changed = true; changed;)
        {
            changed = false;
            for (const std::size_t index : sorted)
            {
                const PageBranch& branch = branches[index];
                NamedPage* const parent = Named(branch.Parent);
                NamedPage* const child = Named(branch.Child);
                if (added[index] || !parent || !child || parent == child || (child->Page->Rows.empty() && !child->Page->Persistent))
                {
                    continue;
                }
                OptionRow link = OptionRow::Link(branch.Label, child->Page);
                link.generated = true;
                parent->Page->Add(std::move(link), branch.Order);
                added[index] = changed = true;
            }
        }
        entries.clear();
        for (NamedPage& named : pages)
        {
            if ((!named.Page->Rows.empty() || named.Page->Persistent) && !isBranch(named.Page.get()))
            {
                entries.push_back(named.Page.get());
            }
        }
        std::ranges::stable_sort(entries, {}, &OptionPage::Order);
        linked = true;
    }

    OptionPage* OptionCatalog::Find(std::string_view id)
    {
        if (!linked)
        {
            Refresh();
        }
        NamedPage* const found = Named(id);
        return found ? found->Page.get() : nullptr;
    }

    std::span<OptionPage* const> OptionCatalog::GetEntries()
    {
        if (!linked)
        {
            Refresh();
        }
        return entries;
    }
}
