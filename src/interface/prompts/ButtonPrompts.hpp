#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class ButtonPrompts
    {
    public:
        static bool publish(const blackout::ModAPI& api, const char* directory);

    private:
        static int legend(const char* label);
    };
}
