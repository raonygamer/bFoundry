#pragma once

#include <blackout/apt/AptCharacter.hpp>

#include <blackout/GPointer.hpp>

namespace blackout::apt
{
    class Script;
}

namespace blackout::ui
{
    class ClipGeometry;
}

namespace blackout::ui::animation
{
    // The menus' movie as the layout finds it once Apt has advanced it: the movie in level
    // 4, its Main clip, and what measures and changes them. Borrowed for one pass, on the
    // title's thread.
    struct MenuFrame
    {
        GPointer<apt::CIH> Root;
        GPointer<apt::CIH> Main;
        apt::Script& Script;
        ClipGeometry& Geometry;
    };
}
