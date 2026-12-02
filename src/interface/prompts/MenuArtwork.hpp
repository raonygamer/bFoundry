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
        static void stop();
    };
}
