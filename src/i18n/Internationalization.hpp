#pragma once
#include <blackout/ModAPI.hpp>

namespace localization
{
    class Internationalization
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        static void event(const blackout::EventInfo& event);
    };
}
