#pragma once

#include <foundry/host/render/NativeVertex.hpp>

/// @file
/// Runtime triangles that sample images owned by bRunner, interleaved with the title's drawing.
namespace foundry::host::nv2a
{
    /// Shared layout for native drawing in a game pass or independent of it.
    using render::NativeVertex;

    /// Which transfer curve the color of a native image already includes.
    enum class NativeEncoding : std::uint8_t
    {
        Title,   ///< Apply the title's ramp to the image together with the scene.
        Display, ///< Preserve already graded SDR colors when drawing into the scene.
    };

    /// How a runtime batch participates in the current depth buffer.
    enum class NativeDepth : std::uint8_t
    {
        Overlay, ///< Interface elements independent of depth.
        Test,    ///< Annotations occluded by the scene.
        Write    ///< Opaque scene geometry.
    };

    /// Clipping rectangle for a native draw in title surface pixels.
    struct NativeClip
    {
        float Left = 0.f;   ///< Left edge, included in the draw.
        float Top = 0.f;    ///< Top edge, included in the draw.
        float Right = 0.f;  ///< Right edge, excluded from the draw.
        float Bottom = 0.f; ///< Bottom edge, excluded from the draw.
    };
}
