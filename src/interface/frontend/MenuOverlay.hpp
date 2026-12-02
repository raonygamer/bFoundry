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

    private:
        static void sample(const char* page, std::uint32_t root);
        static bool visible(const char* page);
        static void draw(const blackout::HUDCanvas& canvas, float fps, const char* page);
    };
}
