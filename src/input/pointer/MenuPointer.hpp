#pragma once

#include "fixes/FrontEndLayout.hpp"
#include "ui/ClipGeometry.hpp"
#include "ui/PointerNavigation.hpp"

#include <blackout/GSymbol.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::input
{
    class DesktopWindow;
    class KeyboardPad;

    // The mouse in the front end's menus: each frame a menu page runs, it sets the window's
    // menu mode, which shows the pointer while the keyboard and mouse are used; the pointer
    // then works the menu as PointerNavigation does, and a click starts a page that waits for
    // a press. Films are not menus. Its hook runs on the title's thread.
    class MenuPointer
    {
    public:
        MenuPointer(const GSymbolTable& symbols, DesktopWindow& window, KeyboardPad& pad);

        // Places the hook where the game's code is as it expects; false where it is not.
        bool install(HookGroup& hooks);

    private:
        void update(fixes::layout::FrontEnd& frontEnd);

        DesktopWindow& m_Window;
        KeyboardPad& m_Pad;
        ui::ClipGeometry m_Geometry;
        ui::PointerNavigation m_Navigation;
        bool m_Down = false;
    };
}
