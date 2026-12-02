#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class PromptWording
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
    };
}
