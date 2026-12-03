#pragma once
#include <blackout/MenuOverlay.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class MenuOverlay
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static void release();
        static void onMovieDraw(std::uint32_t root);
        // what belongs on a menu page, drawn within its movie's pass
        static void drawInPage(const blackout::HUDCanvas& canvas);

    private:
        static void drawTitle(const blackout::HUDCanvas& canvas, const char* page);
        static void sample(const char* page, std::uint32_t root);
        static bool visible(const char* page);
        static void draw(const blackout::HUDCanvas& canvas, float fps, const char* page);
    };
}
