#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/ClipGeometry.hpp>
#include <blackout/ui/PointerNavigation.hpp>

#include <blackout/GSymbol.hpp>

#include <functional>
#include <utility>

namespace blackout::ui
{
    class FrontEndUpdate;
}

namespace blackout::input
{
    class DesktopWindow;
    class KeyboardPad;

    // The mouse in the front end's menus: each frame a menu page runs, it sets the window's
    // menu mode, which shows the pointer while the keyboard and mouse are used; the pointer
    // then works the menu as PointerNavigation does, and a click starts a page that waits for
    // a press. Films are not menus. Its hook runs on the title's thread.
    class BLACKOUT_API MenuPointer
    {
    public:
        MenuPointer(const GSymbolTable& symbols, DesktopWindow& window, KeyboardPad& pad);

        // Runs on each of the front end's updates; false where they are not hooked.
        bool install(ui::FrontEndUpdate& frontEnd);

        // While suspended returns true, the pointer leaves the menus to the keyboard and the
        // controllers, as while a full-screen scene shows; before the title runs.
        void setSuspended(std::function<bool()> suspended)
        {
            m_Suspended = std::move(suspended);
        }

        // Where the menu is drawn away from its own place, which the pointer is over;
        // before the title runs.
        void setDrawnOffset(ui::PointerNavigation::DrawnOffset offset)
        {
            m_Navigation.setDrawnOffset(std::move(offset));
        }

    private:
        void update(fixes::layout::FrontEnd& frontEnd);

        DesktopWindow& m_Window;
        KeyboardPad& m_Pad;
        ui::ClipGeometry m_Geometry;
        ui::PointerNavigation m_Navigation;
        std::function<bool()> m_Suspended;
        bool m_Down = false;
    };
}
