#pragma once

#include <foundry/Export.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::fixes::layout
{
    struct FrontEnd;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;

    namespace scene
    {
        class Scene;
        class SceneManager;
    }

    // Scenes shown in place of the front end's pages: each time the front end shows a page
    // with a scene for it, the scene is made and pushed, before the page's first frame is
    // drawn, and taken off once the front end shows another page or goes. The page's movie
    // still runs underneath, so that the natives and variables it registers are there for
    // the scene; a scene that hides the menus and is modal, as widgets::AptScene is, stands
    // in for it. On the title's thread.
    class FOUNDRY_API PageScenes
    {
    public:
        using Factory = std::function<std::unique_ptr<scene::Scene>()>;

        PageScenes(FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes);
        PageScenes(const PageScenes&) = delete;
        PageScenes& operator=(const PageScenes&) = delete;
        ~PageScenes();

        // Shows what factory makes in place of page, by its movie's name, as "MainMenu", from
        // the next time the front end shows it; replaces the factory page had. A factory that
        // makes nothing leaves the page as it is.
        void replace(std::string page, Factory factory);
        // Leaves page to its movie again, taking its scene off where it shows: false where it
        // had no factory. A mod that is reloadable removes its pages in its Stop.
        bool remove(std::string_view page);

        // The scene shown for the page shown, or null.
        scene::Scene* shown() const noexcept;

    private:
        struct Entry
        {
            std::string Page;
            Factory Make;
        };

        void show(std::string_view page);
        void takeOff();

        scene::SceneManager& m_Scenes;
        std::vector<Entry> m_Entries;
        // The page last seen, and the scene made for it, which may have closed itself.
        std::string m_Page;
        scene::Scene* m_Shown = nullptr;
    };
}
