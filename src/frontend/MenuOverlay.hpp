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

    private:
        static void sample(const char* page, std::uint32_t root);
        static bool visible(const char* page);
        static void draw(const blackout::CaptionCanvas& canvas, float fps, const char* page);
        static const blackout::ModAPI* s_API;
        static blackout::ServiceLease s_Clips;
    };
}
