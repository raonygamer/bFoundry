#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/WidgetScene.hpp>

namespace foundry::ui
{
    class PageScripts;
}

namespace foundry::ui::widgets
{
    // A widget scene that stands in for the front end's Apt menus: modal, and hiding them
    // while it is on the stack, with what their pages' scripts do to the game in scripts():
    // natives, extern variables and pages. Pushed as it is, or made for a page by
    // PageScenes. See docs/ui-scenes.md.
    class FOUNDRY_API AptScene : public WidgetScene
    {
    public:
        // With the runtime's page scripts.
        AptScene();
        explicit AptScene(PageScripts& scripts);

        PageScripts& scripts() const noexcept
        {
            return m_Scripts;
        }

    private:
        PageScripts& m_Scripts;
    };
}
