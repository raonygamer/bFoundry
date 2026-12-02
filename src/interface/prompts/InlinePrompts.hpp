#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class InlinePrompts
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void update(bool keyboard);
        static void stop();
    };
}
