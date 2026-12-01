#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class FocusAudio
    {
    public:
        static bool publish(const blackout::ModAPI& api, const char* directory);

    private:
        static bool shouldMute(void* window);
    };
}
