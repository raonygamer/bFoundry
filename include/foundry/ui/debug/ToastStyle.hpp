#pragma once

#include <foundry/ui/scene/Geometry.hpp>

/// Shared appearance of the log notifications and the frame counter at 1080 lines.
namespace foundry::ui::debug::toast
{
    inline constexpr scene::Colour Curtain = scene::RGBA(9, 16, 16, 0xD0); ///< Translucent backing.
    inline constexpr scene::Colour Accent = scene::RGBA(0x6F, 0xC8, 0x8C); ///< Runtime accent ink.
    inline constexpr float TextSize = 15.f;                                ///< Height of the monospace text.
    inline constexpr float BarWidth = 3.f;                                 ///< Width of the source stripe.
}
