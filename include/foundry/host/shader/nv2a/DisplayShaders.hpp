#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <vector>

/// @file
/// Display passes for the console's palette gamma ramp, resampling and output color transforms.

/// Generates SPIR-V for NV2A state and for the display, surface and native drawing passes.
namespace foundry::host::shader::nv2a
{
    /// Source texture for copying, gamma correction and output color transforms.
    constexpr std::uint32_t DisplaySourceBinding = 2;
    /// A 256 by 1 texture whose texel i holds the red, green and blue ramps' entry i.
    constexpr std::uint32_t DisplayRampBinding = 3;
    /// Number of texels in the display ramp, one per possible byte value.
    constexpr std::uint32_t DisplayRampEntries = 256;

    /// Generates a full-screen triangle from three vertex indices without attributes, passing texture coordinates
    /// from zero to one across the target.
    ///
    /// @return Vertex module in SPIR-V words.
    FOUNDRY_API std::vector<std::uint32_t> WriteDisplayVertexShader();
    /// Builds a display pass that looks up each color channel separately in the ramp and preserves the source
    /// alpha.
    ///
    /// @return Fragment module in SPIR-V words.
    FOUNDRY_API std::vector<std::uint32_t> WriteGammaFragmentShader();
    /// Builds a resampling pass that copies the color at DisplaySourceBinding to a target of another size.
    ///
    /// @return Fragment module in SPIR-V words.
    FOUNDRY_API std::vector<std::uint32_t> WriteCopyFragmentShader();
}
