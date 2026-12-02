#pragma once
#include <blackout/GamepadPrompts.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class ControllerArtwork
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static blackout::ButtonPrompt resolve(blackout::GamepadFamily family, int physical);
        static blackout::ButtonPrompt physical(int index);
        static blackout::ButtonPrompt action(int index);
        static const char* legend(int button, const char* key, bool keyboard);

    private:
        static const blackout::ActiveGamepad* s_Active;
        static const blackout::GamepadHardware* s_Legacy;
    };
}
