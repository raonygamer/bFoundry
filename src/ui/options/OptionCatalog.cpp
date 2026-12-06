#include <blackout/ui/options/OptionCatalog.hpp>

#include <blackout/ui/options/SharedPages.hpp>

#include <algorithm>
#include <format>
#include <numeric>
#include <tuple>
#include <utility>

namespace blackout::ui::options
{
    namespace
    {
        // The ids of mods' tabs, ahead of the mod's ID and the tab's.
        constexpr std::string_view ModTabPrefix = "mod-tab.";
    }

    OptionRow::OptionRow(std::string label, Kind kind) :
        m_Label(std::move(label)),
        m_Kind(std::move(kind))
    {
    }

    OptionRow OptionRow::toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write)
    {
        return OptionRow(std::move(label), Toggle{ std::move(read), std::move(write) });
    }

    OptionRow OptionRow::range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write)
    {
        return OptionRow(std::move(label), Range{ least, std::max(least, most), std::max(step, 1), std::move(unit), std::move(read), std::move(write) });
    }

    OptionRow OptionRow::choice(std::string label, std::vector<std::string> names, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write)
    {
        return OptionRow(std::move(label), Choice{ std::move(names), std::move(read), std::move(write) });
    }

    OptionRow OptionRow::custom(std::string label, std::function<std::string()> value, std::function<bool(int)> step, std::function<bool()> press)
    {
        return OptionRow(std::move(label), Custom{ std::move(value), std::move(step), std::move(press) });
    }

    OptionRow OptionRow::link(std::string label, std::shared_ptr<OptionPage> page)
    {
        return OptionRow(std::move(label), Link{ std::move(page) });
    }

    OptionRow OptionRow::action(std::string label, std::function<void()> run)
    {
        return OptionRow(std::move(label), Action{ std::move(run) });
    }

    OptionPage* OptionRow::linked() const noexcept
    {
        const auto* link = std::get_if<Link>(&m_Kind);
        return link ? link->Page.get() : nullptr;
    }

    void OptionRow::setAvailable(std::function<bool()> available)
    {
        m_Available = std::move(available);
    }

    bool OptionRow::available() const
    {
        return !m_Available || m_Available();
    }

    void OptionRow::setDetails(std::shared_ptr<OptionPage> page)
    {
        m_Details = std::move(page);
    }

    OptionPage* OptionRow::details() const
    {
        return m_Details && !m_Details->Rows.empty() && available() ? m_Details.get() : nullptr;
    }

    std::string OptionRow::value() const
    {
        if (std::holds_alternative<Link>(m_Kind) || std::holds_alternative<Action>(m_Kind))
        {
            return {};
        }
        if (const auto* custom = std::get_if<Custom>(&m_Kind))
        {
            return custom->Value ? custom->Value() : std::string();
        }
        if (const auto* toggle = std::get_if<Toggle>(&m_Kind))
        {
            return toggle->Read() ? "blackout-i18n/on" : "blackout-i18n/off";
        }
        if (const auto* choice = std::get_if<Choice>(&m_Kind))
        {
            const std::int32_t index = choice->Read();
            return index >= 0 && static_cast<std::size_t>(index) < choice->Names.size() ? choice->Names[static_cast<std::size_t>(index)] : std::string();
        }
        const auto& range = std::get<Range>(m_Kind);
        return std::to_string(range.Read()) + range.Unit;
    }

    bool OptionRow::step(int direction)
    {
        if (std::holds_alternative<Link>(m_Kind) || std::holds_alternative<Action>(m_Kind))
        {
            return false;
        }
        if (auto* custom = std::get_if<Custom>(&m_Kind))
        {
            return custom->Step && custom->Step(direction > 0 ? 1 : -1);
        }
        if (std::holds_alternative<Toggle>(m_Kind))
        {
            return press();
        }
        if (auto* choice = std::get_if<Choice>(&m_Kind))
        {
            const auto count = static_cast<std::int32_t>(choice->Names.size());
            if (count < 2)
            {
                return false;
            }
            choice->Write(((choice->Read() + (direction > 0 ? 1 : -1)) % count + count) % count);
            return true;
        }
        auto& range = std::get<Range>(m_Kind);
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

    bool OptionRow::press()
    {
        if (auto* action = std::get_if<Action>(&m_Kind))
        {
            if (action->Run)
            {
                action->Run();
            }
            return true;
        }
        if (std::holds_alternative<Link>(m_Kind))
        {
            return false;
        }
        if (auto* custom = std::get_if<Custom>(&m_Kind))
        {
            return custom->Press && custom->Press();
        }
        if (auto* toggle = std::get_if<Toggle>(&m_Kind))
        {
            toggle->Write(!toggle->Read());
            return true;
        }
        if (std::holds_alternative<Choice>(m_Kind))
        {
            return step(1);
        }
        return false;
    }

    void OptionPage::add(OptionRow row, std::int32_t order)
    {
        row.m_Order = order;
        const auto after = std::ranges::upper_bound(Rows, order, {}, &OptionRow::order);
        Rows.insert(after, std::move(row));
    }

    void OptionCatalog::setControlSetup(std::shared_ptr<OptionPage> page)
    {
        m_ControlSetup = std::move(page);
    }

    OptionCatalog::NamedPage* OptionCatalog::named(std::string_view id) noexcept
    {
        const auto found = std::ranges::find(m_Pages, id, &NamedPage::ID);
        return found == m_Pages.end() ? nullptr : &*found;
    }

    std::shared_ptr<OptionPage> OptionCatalog::page(std::string_view id, std::string title, std::int32_t order)
    {
        m_Linked = false;
        if (NamedPage* const existing = named(id))
        {
            existing->Page->Order = std::min(existing->Page->Order, order);
            return existing->Page;
        }
        auto made = std::make_shared<OptionPage>();
        made->Title = std::move(title);
        made->Order = order;
        m_Pages.push_back({ std::string(id), made });
        return made;
    }

    void OptionCatalog::branch(std::string_view parent, std::string_view child, std::string label, std::int32_t order)
    {
        m_Linked = false;
        m_Branches.push_back({ std::string(parent), std::string(child), std::move(label), order });
    }

    std::shared_ptr<OptionPage> OptionCatalog::modTab(std::string_view mod, std::string_view tab, std::string title, std::int32_t order)
    {
        page(pages::ModSettings.ID, std::string(pages::ModSettings.Title), pages::ModSettings.Order)->Persistent = true;
        const std::string id = std::format("{}{}.{}", ModTabPrefix, mod, tab);
        const bool made = named(id) == nullptr;
        std::shared_ptr<OptionPage> shown = page(id, title, order);
        if (made)
        {
            shown->Persistent = true;
            branch(pages::ModSettings.ID, id, std::move(title), order);
        }
        return shown;
    }

    void OptionCatalog::removeModTabs(std::string_view mod)
    {
        const std::string prefix = std::format("{}{}.", ModTabPrefix, mod);
        const auto ofMod = [&prefix](std::string_view id)
        {
            return id.starts_with(prefix);
        };
        std::vector<const OptionPage*> removed;
        for (const NamedPage& named : m_Pages)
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
        for (NamedPage& named : m_Pages)
        {
            std::erase_if(named.Page->Rows, [&](const OptionRow& row)
            {
                return row.linked() && std::ranges::contains(removed, row.linked());
            });
        }
        std::erase_if(m_Pages, [&](const NamedPage& named)
        {
            return ofMod(named.ID);
        });
        std::erase_if(m_Branches, [&](const Branch& branch)
        {
            return ofMod(branch.Child);
        });
        m_Linked = false;
    }

    void OptionCatalog::link()
    {
        const auto isBranch = [this](const OptionPage* page)
        {
            return std::ranges::any_of(m_Branches, [&](const Branch& branch)
            {
                const NamedPage* const child = named(branch.Child);
                return child && child->Page.get() == page;
            });
        };
        // Links made before are made again, as their pages may have filled since.
        for (NamedPage& named : m_Pages)
        {
            std::erase_if(named.Page->Rows, [&](const OptionRow& row)
            {
                return row.linked() && isBranch(row.linked());
            });
        }
        // A page of links only shows once a page it links to has rows, which may itself be
        // one of links: as many passes as pages can nest.
        std::vector<bool> added(m_Branches.size(), false);
        // Links of one order by their pages' ids, as mods' tabs are listed by the mods'.
        std::vector<std::size_t> sorted(m_Branches.size());
        std::iota(sorted.begin(), sorted.end(), std::size_t(0));
        std::ranges::stable_sort(sorted, {}, [this](std::size_t index)
        {
            return std::tie(m_Branches[index].Order, m_Branches[index].Child);
        });
        for (bool changed = true; changed;)
        {
            changed = false;
            for (const std::size_t index : sorted)
            {
                const Branch& branch = m_Branches[index];
                NamedPage* const parent = named(branch.Parent);
                NamedPage* const child = named(branch.Child);
                if (added[index] || !parent || !child || parent == child || (child->Page->Rows.empty() && !child->Page->Persistent))
                {
                    continue;
                }
                parent->Page->add(OptionRow::link(branch.Label, child->Page), branch.Order);
                added[index] = changed = true;
            }
        }
        m_Entries.clear();
        for (NamedPage& named : m_Pages)
        {
            if ((!named.Page->Rows.empty() || named.Page->Persistent) && !isBranch(named.Page.get()))
            {
                m_Entries.push_back(named.Page.get());
            }
        }
        std::ranges::stable_sort(m_Entries, {}, &OptionPage::Order);
        m_Linked = true;
    }

    OptionPage* OptionCatalog::find(std::string_view id)
    {
        if (!m_Linked)
        {
            link();
        }
        NamedPage* const found = named(id);
        return found ? found->Page.get() : nullptr;
    }

    std::span<OptionPage* const> OptionCatalog::entries()
    {
        if (!m_Linked)
        {
            link();
        }
        return m_Entries;
    }
}
