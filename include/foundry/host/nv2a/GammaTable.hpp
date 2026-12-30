#pragma once

#include <array>
#include <cstdint>

/// @file
/// Color lookup tables shared by native images and the display pass.
namespace foundry::host::nv2a
{
    /// Number of addressable entries per channel of an eight-bit display ramp.
    constexpr std::uint32_t GammaLevels = 256;
    /// One opaque BGRA8 texel per input value.
    using GammaTable = std::array<std::uint8_t, GammaLevels * 4>;

    /// Finds the closest representable color independently for each display channel.
    ///
    /// @param ramp Forward transfer in BGRA order. Channels may clip, repeat or reverse.
    /// @return The first input reaching each desired output, choosing the nearer neighbor at gaps.
    constexpr GammaTable InverseGamma(const GammaTable& ramp) noexcept
    {
        GammaTable inverse = {};
        for (unsigned channel = 0; channel < 3; ++channel)
        {
            std::array<unsigned, GammaLevels> input;
            input.fill(GammaLevels);
            for (unsigned i = 0; i < GammaLevels; ++i)
            {
                auto& first = input[ramp[i * 4 + channel]];
                if (first == GammaLevels)
                    first = i;
            }
            // Walk all reachable levels once. The first and last also fill the two clipped ends.
            unsigned low = 0;
            while (input[low] == GammaLevels)
                ++low;
            unsigned high = low;
            for (unsigned level = 0; level < GammaLevels; ++level)
            {
                if (high < level)
                {
                    low = high;
                    do
                    {
                        ++high;
                    }
                    while (high < GammaLevels && input[high] == GammaLevels);
                }
                const unsigned nearest = high == GammaLevels || level + level <= low + high ? low : high;
                inverse[level * 4 + channel] = static_cast<std::uint8_t>(input[nearest]);
            }
        }
        for (unsigned i = 0; i < GammaLevels; ++i)
            inverse[i * 4 + 3] = 0xFF;
        return inverse;
    }
}
