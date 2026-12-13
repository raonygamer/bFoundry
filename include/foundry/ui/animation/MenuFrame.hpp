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
    /// Movie and services borrowed for one layout pass after Apt advances.
    ///
    /// @note Use only on the title's thread. BLACK places the page on level 4 with its contents under Main.
    struct MenuFrame
    {
        GPointer<apt::CIH> Root; ///< Root of the loaded menu movie.
        GPointer<apt::CIH> Main; ///< Page timeline holding the selector and row container.
        apt::Script& Script;     ///< Access to the movie's ActionScript objects and clip duplication.
        ClipGeometry& Geometry;  ///< Measures clip bounds for fitting and hit tests.
    };
}
