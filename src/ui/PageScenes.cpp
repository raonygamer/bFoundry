#include <foundry/ui/PageScenes.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui
{
    PageScenes::PageScenes(FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes) :
        m_Scenes(scenes)
    {
        frontEnd.add("scenes in place of pages", [this](fixes::layout::FrontEnd& current)
        {
            show(current.page());
        });
        frameEnd.add("taking pages' scenes off", [this]
        {
            const fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
            if (!frontEnd || !frontEnd->Ready)
            {
                show({});
            }
            else if (m_Shown && !m_Scenes.contains(m_Shown))
            {
                // It closed itself; the page stays as its movie shows it until the next.
                m_Shown = nullptr;
            }
        });
    }

    PageScenes::~PageScenes()
    {
        takeOff();
    }

    void PageScenes::replace(std::string page, Factory factory)
    {
        const auto found = std::ranges::find(m_Entries, page, &Entry::Page);
        if (found != m_Entries.end())
        {
            found->Make = std::move(factory);
            return;
        }
        m_Entries.push_back({ .Page = std::move(page), .Make = std::move(factory) });
    }

    bool PageScenes::remove(std::string_view page)
    {
        const auto found = std::ranges::find(m_Entries, page, &Entry::Page);
        if (found == m_Entries.end())
        {
            return false;
        }
        m_Entries.erase(found);
        if (m_Page == page)
        {
            takeOff();
        }
        return true;
    }

    scene::Scene* PageScenes::shown() const noexcept
    {
        return m_Shown && m_Scenes.contains(m_Shown) ? m_Shown : nullptr;
    }

    void PageScenes::show(std::string_view page)
    {
        if (page == m_Page)
        {
            return;
        }
        takeOff();
        m_Page = page;
        const auto found = std::ranges::find(m_Entries, page, &Entry::Page);
        if (page.empty() || found == m_Entries.end() || !found->Make)
        {
            return;
        }
        if (std::unique_ptr<scene::Scene> made = found->Make())
        {
            m_Shown = &m_Scenes.push(std::move(made));
        }
    }

    void PageScenes::takeOff()
    {
        if (m_Shown && m_Scenes.contains(m_Shown))
        {
            m_Scenes.remove(*m_Shown);
        }
        m_Shown = nullptr;
    }
}
