#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/Script.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>

#include <blackout/GSymbol.hpp>

namespace blackout::ui
{
    class FrontEndUpdate;
}

namespace blackout::input
{
    class DesktopWindow;

    // Typing on the front end's virtual keyboard, where the profile's name is entered: while
    // its page runs, the keyboard types into the name as the page's own keys do, a character
    // a frame, Backspace and Space as its keys and Enter as DONE. Its hook runs on the
    // title's thread.
    class BLACKOUT_API ProfileKeyboard
    {
    public:
        ProfileKeyboard(const GSymbolTable& symbols, DesktopWindow& window);

        // Runs on each of the front end's updates; false where they are not hooked.
        bool install(ui::FrontEndUpdate& frontEnd);

    private:
        void update(fixes::layout::FrontEnd& frontEnd);
        void type(fixes::layout::FrontEnd& frontEnd, char32_t character);

        DesktopWindow& m_Window;
        apt::Script m_Script;
    };
}
