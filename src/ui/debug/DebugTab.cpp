#include <foundry/ui/debug/DebugTab.hpp>

#include <stdexcept>
#include <utility>

namespace foundry::ui::debug
{
    namespace
    {
        /// Title-thread registrations in start order.
        std::vector<DebugTab*> Tabs;
    }

    DebugTab::DebugTab(std::string caption) :
        title(std::move(caption)),
        slot(Tabs.size())
    {
        if (title.empty())
            throw std::invalid_argument("Empty debug tab title");
        Tabs.push_back(this);
    }

    DebugTab::~DebugTab()
    {
        Tabs[slot] = nullptr;
    }

    void DebugTab::Refresh() noexcept
    {
        ++revision;
    }

    std::uint64_t DebugTab::GetRevision() const noexcept
    {
        return revision;
    }

    const std::string& DebugTab::GetCaption() const noexcept
    {
        return title;
    }

    std::span<DebugTab* const> DebugTab::Registered() noexcept
    {
        return Tabs;
    }
}
