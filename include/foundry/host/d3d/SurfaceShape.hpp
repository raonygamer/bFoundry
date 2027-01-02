#pragma once

#include <cstdint>

namespace foundry::host::d3d
{
    /// Pixel dimensions and row stride shared by XDK surfaces and linear textures.
    struct SurfaceShape
    {
        static constexpr std::uint32_t PitchAlignment = 64; ///< Bytes per unit of encoded pitch.

        std::uint32_t Width;  ///< Pixels across a row.
        std::uint32_t Height; ///< Rows of pixels.
        std::uint32_t Pitch;  ///< Bytes between successive rows.

        /// @param size Packed size word from a linear texture or surface.
        /// @return Dimensions and pitch including the implicit final unit of each field.
        static constexpr SurfaceShape Linear(std::uint32_t size) noexcept
        {
            return { (size & 0xFFF) + 1, (size >> 12 & 0xFFF) + 1, ((size >> 24) + 1) * PitchAlignment };
        }

        /// @return Packed size for a linear resource with an aligned pitch.
        constexpr std::uint32_t Pack() const noexcept
        {
            return (Width - 1) | (Height - 1) << 12 | (Pitch / PitchAlignment - 1) << 24;
        }
    };
}
