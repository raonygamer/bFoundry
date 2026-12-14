#include <foundry/ui/options/OptionNavigator.hpp>

#include <foundry/events/EventBus.hpp>
#include <foundry/ui/options/OptionEvents.hpp>

#include <algorithm>

namespace foundry::ui::options
{
    OptionNavigator::OptionNavigator(OptionCatalog& source) noexcept :
        catalog(source)
    {
    }

    OptionNavigator::~OptionNavigator()
    {
        Close();
    }

    bool OptionNavigator::Contains(OptionPage* parent, const OptionPage* child)
    {
        if (!parent)
        {
            return std::ranges::contains(catalog.GetEntries(), child);
        }
        return std::ranges::any_of(parent->Rows, [child](const OptionRow& row)
        {
            return row.GetLinked() == child || row.GetDetails() == child;
        });
    }

    OptionPage* OptionNavigator::GetPage()
    {
        OptionPage* parent = nullptr;
        for (OptionPage* page : path)
        {
            if (!Contains(parent, page))
            {
                path.clear();
                return nullptr;
            }
            parent = page;
        }
        return parent;
    }

    bool OptionNavigator::Open(OptionPage* page)
    {
        OptionPage* const current = GetPage();
        if (!page || !Contains(current, page) || page->Rows.empty() || std::ranges::contains(path, page))
        {
            return false;
        }
        if (current && current->Closed)
        {
            current->Closed();
        }
        path.push_back(page);
        if (page->Opened)
        {
            page->Opened();
        }
        return true;
    }

    bool OptionNavigator::Back()
    {
        OptionPage* const current = GetPage();
        if (!current)
        {
            return false;
        }
        path.pop_back();
        if (current->Closed)
        {
            current->Closed();
        }
        if (OptionPage* const parent = GetPage(); parent && parent->Opened)
        {
            parent->Opened();
        }
        return true;
    }

    void OptionNavigator::Close()
    {
        OptionPage* const current = GetPage();
        path.clear();
        if (current && current->Closed)
        {
            current->Closed();
        }
    }

    bool OptionNavigator::Command(std::size_t row, black::MenuInput command)
    {
        OptionPage* const page = GetPage();
        return page && page->Command && page->Command(row, command);
    }

    bool OptionNavigator::Change(std::size_t index, int direction)
    {
        OptionPage* const page = GetPage();
        if (!page || index >= page->Rows.size())
        {
            return false;
        }
        OptionRow& row = page->Rows[index];
        if (!row.IsAvailable())
        {
            return false;
        }
        if (!direction)
        {
            if (OptionPage* const link = row.GetLinked())
            {
                return Open(link);
            }
            if (OptionPage* const details = row.GetDetails())
            {
                return Open(details);
            }
        }
        const bool changed = direction ? row.Step(direction) : row.Press() || row.Step(1);
        if (changed && catalog.events && GetPage() == page)
        {
            OptionActivated event(*page, index, std::nullopt, direction);
            catalog.events->Publish(event);
        }
        return changed;
    }

    bool OptionNavigator::Run(OptionCommand command)
    {
        OptionPage* const page = GetPage();
        const auto index = static_cast<std::size_t>(command);
        if (!page || index >= page->Actions.size())
        {
            return false;
        }
        const OptionAction& action = page->Actions[index];
        if (!action.Run || (action.Enabled && !action.Enabled()) || !action.Run())
        {
            return false;
        }
        if (catalog.events && GetPage() == page)
        {
            OptionActivated event(*page, std::nullopt, command, 0);
            catalog.events->Publish(event);
        }
        return true;
    }
}
