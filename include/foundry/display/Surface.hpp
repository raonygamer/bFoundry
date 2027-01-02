#pragma once

#include <foundry/black/LightVolume.hpp>
#include <foundry/host/render/DrawTypes.hpp>

namespace foundry::display
{
    /// Camera-relative parameters for the additive volume program.
    struct VolumeLighting
    {
        std::array<float, 4> Face; ///< Colour along the normal.
        std::array<float, 4> Edge; ///< Colour at grazing incidence.
        std::array<float, 3> Eye;  ///< Camera in local coordinates.
        float Range;               ///< Distance before opacity falls off.
    };

    static_assert(sizeof(VolumeLighting) == 48 && offsetof(VolumeLighting, Range) == 44);

    /// @param volume Per-strip shading data from material kind ten.
    /// @param transform Rigid pose of the light mesh.
    /// @param eye Camera origin in world coordinates.
    /// @param modulation Optional opacity multiplier or packed negative colour shift.
    /// @return Material vectors used with the shared scene transform table.
    FOUNDRY_API VolumeLighting VolumeLight(const black::LightVolume& volume, const black::DrawTransform& transform, const std::array<float, 3>& eye, const float* modulation) noexcept;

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

    /// Rotate the world polynomial into the weapon frame and fold the firing light into its coefficients.
    /// @param light World-space diffuse lighting.
    /// @param transform Weapon attachment in the active camera.
    /// @param firing Whether BLACK is illuminating the viewmodel during a shot.
    /// @return Local coefficients matching the program at USA 0x2A8FA8.
    FOUNDRY_API SurfaceLighting WeaponLight(const SurfaceLighting& light, const black::DrawTransform& transform, bool firing) noexcept;

    /// Set depth writes, culling and blending for a new material.
    /// @param draw Reusable draw template.
    /// @param flags Material flags at offset one.
    FOUNDRY_API void SetSurfaceState(host::render::DrawCall& draw, std::uint8_t flags) noexcept;
}
