#pragma once

#include <cstdint>

namespace foundry::ui::widgets
{
    // A widget's property a Tween moves.
    enum class Property : std::uint8_t
    {
        X,
        Y,
        Width,
        Height,
        ScaleX,
        ScaleY,
        Rotation,
        Opacity
    };

    // How a Tween's progress, from 0 to 1, becomes its value's.
    enum class Easing : std::uint8_t
    {
        Linear,
        InCubic,
        OutCubic,
        InOutCubic,
        // Overshoots a little, then settles.
        OutBack
    };

    // progress through easing, both from 0 to 1.
    float ease(Easing easing, float progress) noexcept;
}
