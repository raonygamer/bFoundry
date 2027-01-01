#pragma once

#include <foundry/black/DrawMesh.hpp>
#include <foundry/host/render/DrawTypes.hpp>

namespace foundry::display
{
    /// Fragment parameters for diffuse surfaces. XYZ channels use the same world basis as the scene.
    struct SurfaceLighting
    {
        std::array<float, 4> Tint;   ///< RGB multiplier and alpha rejection threshold.
        std::array<float, 4> Linear; ///< Linear coefficients and constant term.
        std::array<float, 4> Square; ///< Squared X, Y and Z terms.
        std::array<float, 4> Cross;  ///< XY, YZ and ZX terms.
    };

    static_assert(sizeof(SurfaceLighting) == 64 && offsetof(SurfaceLighting, Cross) == 48);

    /// @param flags Material state byte.
    /// @return Reject alpha up to this threshold, negative when disabled.
    constexpr float SurfaceCutoff(std::uint8_t flags) noexcept
    {
        return flags & 0x20 ? 128.f / 255.f : -1.f;
    }

    /// Expand one lighting sample without rotating the spherical harmonics per mesh.
    /// @param material Surface kind and flags.
    /// @param sample Incident light or null for the title's default sample.
    /// @param gain Camera colour multipliers.
    /// @return World-space irradiance polynomial for the fragment program.
    FOUNDRY_API SurfaceLighting SurfaceLight(const black::DrawMaterial& material, const black::DrawLighting* sample, const std::array<float, 4>& gain) noexcept;

    /// Set depth writes, culling and blending for a new material.
    /// @param draw Reusable draw template.
    /// @param flags Material flags at offset one.
    FOUNDRY_API void SetSurfaceState(host::render::DrawCall& draw, std::uint8_t flags) noexcept;
}
