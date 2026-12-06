#pragma once

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

namespace foundry::apt
{
    class Script;
}

namespace foundry::ui
{
    class ClipGeometry;
}

namespace foundry::ui::animation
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
