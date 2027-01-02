#pragma once

#include <foundry/Identifier.hpp>

#include <array>
#include <cstdint>

namespace foundry::graphics
{
    /// Camera-centred sky before depth-tested world geometry.
    inline constexpr Identifier Sky = Identifier("foundry:sky");

    /// Sky of the reflected camera, before its additive geometry and particles.
    inline constexpr Identifier ReflectedSky = Identifier("foundry:reflected_sky");

    /// Water surfaces in the main scene, after the reflected camera is complete.
    inline constexpr Identifier Water = Identifier("foundry:water");

    /// Opaque world geometry in the active scene camera.
    inline constexpr Identifier World = Identifier("foundry:world");

    /// Animated character meshes in the scene camera, after the primary world list.
    inline constexpr Identifier Characters = Identifier("foundry:characters");

    /// Depth-ordered surfaces after the character list.
    inline constexpr Identifier Translucent = Identifier("foundry:translucent");

    /// Wind-animated ground cover. Each visible unit submits its patch batch in the scene camera.
    inline constexpr Identifier GroundCover = Identifier("foundry:ground_cover");

    /// Projected contact shadows before ground cover.
    inline constexpr Identifier ContactShadows = Identifier("foundry:contact_shadows");

    /// Impact marks on world geometry, rigid props and individual components.
    inline constexpr Identifier Decals = Identifier("foundry:decals");

    /// Screen-space filters after the scene and before the interface.
    inline constexpr Identifier ScreenTint = Identifier("foundry:screen_tint");

    /// World particles in the scene camera.
    inline constexpr Identifier Particles = Identifier("foundry:particles");

    /// Emissions sharing colour and read-only depth with light volumes at the active glow resolution.
    inline constexpr Identifier ParticleGlow = Identifier("foundry:particle_glow");

    /// Eighth-resolution emissions spread over a wider area.
    inline constexpr Identifier ParticleHalo = Identifier("foundry:particle_halo");

    /// Particles submitted by the secondary scene camera.
    inline constexpr Identifier SecondaryParticles = Identifier("foundry:secondary_particles");

    /// Additive light volumes before the particle pass.
    inline constexpr Identifier LightVolumes = Identifier("foundry:light_volumes");

    /// Secondary camera light volumes, independent of main-camera glow.
    inline constexpr Identifier SecondaryLightVolumes = Identifier("foundry:secondary_light_volumes");

    /// Second additive mesh list before particles in the secondary camera.
    inline constexpr Identifier SecondaryEmissions = Identifier("foundry:secondary_emissions");

    /// Intact window panes and simulated glass shards before sparks.
    inline constexpr Identifier Glass = Identifier("foundry:glass");

    /// Additive spark trails in the scene camera.
    inline constexpr Identifier Sparks = Identifier("foundry:sparks");

    /// Additive projectile streaks and laser sights.
    inline constexpr Identifier Tracers = Identifier("foundry:tracers");

    /// Ejected and stationary cartridge cases before the late world list.
    inline constexpr Identifier Casings = Identifier("foundry:casings");

    /// Unsorted world geometry after cartridges and before scene effects.
    inline constexpr Identifier LateWorld = Identifier("foundry:late_world");

    /// First-person flashes in the world camera, after camera blur.
    inline constexpr Identifier MuzzleFlash = Identifier("foundry:muzzle_flash");

    /// Glow composited over the particle view.
    inline constexpr Identifier CompositeGlow = Identifier("foundry:composite_glow");

    /// Scene after camera motion and before muzzle flash.
    inline constexpr Identifier CameraBlur = Identifier("foundry:camera_blur");

    /// Stable identity of the first-person view shared with rendering extensions.
    inline constexpr Identifier Viewmodel = Identifier("foundry:viewmodel");

    /// Colour after preceding layers at the same boundary.
    inline constexpr Identifier SceneColor = Identifier("foundry:scene_color");
    /// Depth from the current view, sampled without modifying the attachment.
    inline constexpr Identifier SceneDepth = Identifier("foundry:scene_depth");
    /// Optional motion image. Only live reads request it.
    inline constexpr Identifier SceneVelocity = Identifier("foundry:scene_velocity");

    /// Three rows of a 3 by 4 transform applied to a column vector, with translation last in each row.
    struct Affine
    {
        float Rows[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }; ///< Identity by default.
    };

    /// Stable instance identity. Reusing its storage never revives a released handle.
    struct Instance
    {
        std::uint32_t Slot = 0;       ///< Index of the first matrix.
        std::uint64_t Generation = 0; ///< Nonzero allocation identity.
    };

    /// One mesh section in authored drawing order.
    struct Section
    {
        Instance Object;               ///< Owner of the transform and optional joint palette.
        std::uint32_t Count = 0;       ///< Number of indices to draw.
        std::uint32_t FirstIndex = 0;  ///< Starting index in element units.
        std::int32_t VertexOffset = 0; ///< Base vertex added to each fetched index.
    };

    /// Offline scene materials available to every producer.
    enum class Shading : std::uint8_t
    {
        VertexColor, ///< Tinted diffuse image, using ColorVertex.
        Lightmap,    ///< Subtractive RGB and intensity alpha in the second image, using LightmapVertex.
        Diffuse,     ///< Quadratic world lighting, using LitVertex.
        Skinned      ///< Skin-local lighting, using SkinVertex.
    };

    /// Vertex tint in BGRA byte order.
    struct ColorVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::uint32_t Tint;            ///< Normalized BGRA. The shader uses half-intensity RGB.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
    };

    /// Rigid vertex with two texture coordinate sets.
    struct LightmapVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
        std::array<float, 2> LightUV;  ///< Lighting coordinates.
    };

    /// Rigid vertex with a packed surface normal.
    struct LitVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::uint32_t Normal;          ///< Signed normalized 11/11/10 XYZ.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
    };

    /// Four-influence animated vertex.
    struct SkinVertex
    {
        std::array<float, 3> Position;         ///< Bind position.
        std::array<std::uint8_t, 4> Weights;   ///< Normalized weights.
        std::array<std::int16_t, 4> JointRows; ///< First palette row for each joint, three times its index.
        std::uint32_t Normal;                  ///< Signed normalized 11/11/10 XYZ.
        std::array<float, 2> UV;               ///< Diffuse coordinates.
    };

    /// Scene blending with source alpha as the weight.
    enum class MeshBlend : std::uint8_t
    {
        Opaque,  ///< Overwrite the target.
        Alpha,   ///< Interpolate between destination and source.
        Add,     ///< Add the weighted source.
        Subtract ///< Subtract the weighted source.
    };

}
