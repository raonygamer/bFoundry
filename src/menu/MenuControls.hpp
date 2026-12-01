#pragma once
#include <blackout/MenuControls.hpp>

namespace ui
{
    class MenuControls
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static blackout::ButtonState appendButton(const blackout::MenuScript& script, const blackout::ButtonRing& ring, const blackout::MenuButton& button);
    };
}
