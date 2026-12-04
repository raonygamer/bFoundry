#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class HUDLayers
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        // within the pass of a menu movie, before it is drawn: the game's own layers, which the menu then covers
        static void drawBeneathMenu();
    };
}
