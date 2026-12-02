#pragma once
#include <blackout/ControlHUD.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class ControlHUD
    {
    public:
        static bool publish(const blackout::ModAPI& api, const char* directory);

        static void draw(const blackout::ControlCanvas& hud);

    private:
        static void track(const blackout::ControlCanvas& hud, const blackout::TriggerGauge& gauge, float x, float y, float scale);
        static void hint(const blackout::ControlCanvas& hud, int action, float x, float y, float scale, bool keyboard);
    };
}
