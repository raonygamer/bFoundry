#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <vector>

/// @file
/// Shaders for what bRunner draws itself in order with the title (nv2a::NativeVertex).

namespace foundry::host::shader::nv2a
{
    /// Texture binding for the image sampled by the native triangle pass.
    constexpr std::uint32_t NativeImageBinding = 2;

    /// Transforms native draw positions from surface pixels to clip space.
    ///
    /// The vec4 at VertexConstantsBinding scales location 0 by xy and offsets it by zw. Image coordinates at
    /// location 1 and color at location 2 pass through to the fragment stage.
    ///
    /// @return Vertex module in SPIR-V words.
    FOUNDRY_API std::vector<std::uint32_t> WriteNativeVertexShader();
    /// Multiplies the sample from NativeImageBinding by the interpolated vertex color.
    ///
    /// @return Fragment module in SPIR-V words.
    FOUNDRY_API std::vector<std::uint32_t> WriteNativeFragmentShader();
    /// Samples a display-referred image and maps its tinted color back through the inverse title ramp.
    ///
    /// @return Fragment module using NativeImageBinding and DisplayRampBinding.
    FOUNDRY_API std::vector<std::uint32_t> WriteDisplayImageFragmentShader();
}
