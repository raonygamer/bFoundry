#pragma once
#include <blackout/MenuGlyphs.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class MenuArtwork
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static const blackout::MenuGlyphs& service();
        static void clear();
        static bool place(std::uint32_t clip, const char* name);
        static bool isAnchor(std::uint32_t clip);
        static void capture(std::uint32_t root);
        static void draw();
        static void stop();
    };
}
