#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Glass.hpp>
#include <foundry/black/Muzzle.hpp>
#include <foundry/black/Sparks.hpp>
#include <foundry/black/Weapon.hpp>

#include <cstddef>
#include <cstdint>

namespace black
{
    /// Atmospheric inputs used by the main and secondary views.
    /// @note USA 0x1EE92D and 0x1E1500 pass the environment in EBX, RGB in EDI and the
    ///       density on the stack. 0x177840 changes the distance for a secondary view.
    struct FogSettings
    {
        foundry::Padding<0x10> Unknown0;         ///< Before the view distance.
        float Distance;                          ///< Upper bound on the fog coordinate at USA 0x16FB3E.
        foundry::Padding<0x20 - 0x14> Unknown14; ///< Before the colour vector.
        std::array<float, 3> Color;              ///< Normalized RGB.
        foundry::Padding<4> Unknown2C;           ///< Unused fourth lane.
        float Density;                           ///< Fraction of the fog colour at Distance.

        foundry::Padding<0x50 - 0x34> Unknown34; ///< Before the scene tint.
        std::array<float, 3> Tint;               ///< Environment colour at USA 0x16FF2E.

        /// Shared environment at USA 0x1EE92D and 0x16FF29.
        FOUNDRY_API static GPointer<GPointer<const FogSettings>>::Resolved Current;

        /// @return Active environment or null outside a scene.
        static const FogSettings* Get() noexcept
        {
            return Current->Get();
        }

        /// Apply the active fog settings at USA 0x16FAB0. Returns with ret 4 at 0x16FC3C.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<const FogSettings>>, InRegister<bjit::guest::Register::EDI, GPointer<const std::array<float, 3>>>, float)>::Resolved Apply;
    };

    static_assert(offsetof(FogSettings, Distance) == 0x10 && offsetof(FogSettings, Color) == 0x20 && offsetof(FogSettings, Density) == 0x30 && offsetof(FogSettings, Tint) == 0x50);

    /// The two colour layers applied after the viewmodel at USA 0x1EEB44.
    struct ScreenTint
    {
        /// USA 0x16E28F rejects opacity under one percent. 0x16E451 selects the blend.
        struct Layer
        {
            std::array<float, 4> Color;              ///< Tint and opacity.
            std::uint8_t Additive;                   ///< One for additive, zero for source over.
            foundry::Padding<0x30 - 0x11> Unknown11; ///< Interpolation state.
        };

        std::array<Layer, 2> Layers;      ///< Environment then transient tint.
        foundry::Padding<0x20> Unknown60; ///< Animation state.
        std::array<float, 4> Override;    ///< Authored colour and weight at USA 0x16FFED.

        /// USA 0x16FF20 takes display + 0xD300 on the stack and returns with ret 4.
        FOUNDRY_API static GFunction<void(GPointer<ScreenTint>)>::Resolved Draw;
    };

    static_assert(sizeof(ScreenTint::Layer) == 0x30 && offsetof(ScreenTint::Layer, Additive) == 0x10 && offsetof(ScreenTint, Override) == 0x80);

    struct DrawTexture;

    /// Original destinations used to select a beam. Native drawing leaves this storage untouched.
    /// @note USA 0x165634 writes XYZ, 0x159B11 updates UV, 0x16561B addresses the packed tint.
    struct TracerVertex
    {
        std::array<float, 3> Position; ///< World coordinates.
        foundry::Padding<4> UnknownC;  ///< Alignment.
        std::array<float, 2> UV;       ///< Scrolling sprite coordinates.
        std::uint32_t Tint;            ///< Packed diffuse colour.
        foundry::Padding<4> Unknown1C; ///< End of the 32-byte stride.
    };

    static_assert(sizeof(TracerVertex) == 32 && offsetof(TracerVertex, UV) == 16 && offsetof(TracerVertex, Tint) == 24);

    /// Projectile streaks with eighteen active slots, scanned in groups of six at 0x168F20.
    struct Tracers
    {
        static constexpr std::size_t Count = 18;                            ///< Projectile slots at USA 0x16B0C9.
        static constexpr std::size_t ExtraCount = 16;                       ///< Eight vertices per extra sight segment in the 0x1000-byte pool.
        static constexpr std::size_t SegmentCount = Count + 2 + ExtraCount; ///< Projectile and sight endpoints.
        static constexpr std::uint8_t Free = 0xFF;                          ///< Unoccupied slot at USA 0x165930.

        std::array<std::array<TracerVertex, 8>, Count> Projectiles; ///< Original quad destinations, one 256-byte block per shot.
        std::array<std::uint8_t, Count> Lifetime;                   ///< Set to three on submission at 0x168F94.
        foundry::Padding<2> Unknown1212;                            ///< Alignment.
        std::array<std::int32_t, Count> Kind;                       ///< Texture selector, zero or one at USA 0x16B09C and 0x16B0EE.
        foundry::Padding<4> Unknown125C;                            ///< Alignment.
        std::array<TracerVertex, 4> Sight;                          ///< Single sight quad at USA 0x168D7E.
        std::array<TracerVertex, 8> Extension;                      ///< Optional crossed pair at USA 0x168DC6.
        std::uint8_t Active;                                        ///< Sight visible this frame.
        std::uint8_t Extended;                                      ///< Also draw the second segment.
        foundry::Padding<14> Unknown13E2;                           ///< Alignment.
        std::array<std::array<TracerVertex, 8>, ExtraCount> Extra;  ///< Additional beams selected by USA 0x168DE8.
        std::int8_t Vertices;                                       ///< Incremented by eight at USA 0x1ABFA9, cleared on draw.
        foundry::Padding<3> Unknown23F1;                            ///< Alignment.
        std::array<GPointer<const DrawTexture>, 3> Textures;        ///< Two projectile sprites and the sight.

        /// @param offset Destination relative to the start of this list.
        /// @return Stable endpoint index, or SegmentCount for a destination outside the list.
        /// @note USA 0x168F9C and 0x168DF3 shift the first of eight vertices by five.
        static constexpr std::size_t Segment(std::size_t offset) noexcept
        {
            constexpr auto Stride = 8 * sizeof(TracerVertex);
            if (offset < offsetof(Tracers, Lifetime) && offset % Stride == 0)
                return offset / Stride;
            if (offset == offsetof(Tracers, Sight))
                return Count;
            if (offset == offsetof(Tracers, Extension))
                return Count + 1;
            if (offset >= offsetof(Tracers, Extra) && offset < offsetof(Tracers, Vertices) && (offset - offsetof(Tracers, Extra)) % Stride == 0)
                return Count + 2 + (offset - offsetof(Tracers, Extra)) / Stride;
            return SegmentCount;
        }

        /// USA 0x165890 takes the list in ESI, returns AL with a plain ret at 0x165AC1.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<Tracers>>)>::Resolved Initialize;
        /// Texture names supplied by USA 0x1658DE, 0x1658EF and 0x165906.
        FOUNDRY_API static GPointer<const char>::Resolved Primary;
        FOUNDRY_API static GPointer<const char>::Resolved Secondary; ///< Second projectile sprite.
        FOUNDRY_API static GPointer<const char>::Resolved Laser;     ///< Sight beam sprite.
        /// USA 0x165450 takes destination in EAX, end in EDI and start, kind, crossed flag on the stack. Ret 0xC.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<void>>, InRegister<bjit::guest::Register::EDI, GPointer<const Vector4>>, GPointer<const Vector4>, std::uint32_t, std::uint32_t)>::Resolved Build;
        /// USA 0x159AA0 advances each live projectile in the list in EAX. Plain ret at 0x159CC6.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Tracers>>)>::Resolved Advance;
        /// USA 0x178CA4 passes the list in ESI to 0x16AF90, tail call with no arguments at 0x16B1D7.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Tracers>>)>::Resolved Draw;

        /// Adds a segment to the scene's tracer list.
        ///
        /// @note EDX is the list and BL bypasses culling. Aligned start and end on the stack, ret 8 (0x168FD3).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDX, GPointer<Tracers>>, InRegister<bjit::guest::Register::EBX, std::uint32_t>, GPointer<const Vector4>, GPointer<const Vector4>)>::Resolved Add;
    };

    static_assert(offsetof(Tracers, Lifetime) == 0x1200 && offsetof(Tracers, Kind) == 0x1214 && offsetof(Tracers, Sight) == 0x1260);
    static_assert(offsetof(Tracers, Extension) == 0x12E0 && offsetof(Tracers, Active) == 0x13E0 && offsetof(Tracers, Extra) == 0x13F0);
    static_assert(offsetof(Tracers, Vertices) == 0x23F0 && offsetof(Tracers, Textures) == 0x23F4 && sizeof(Tracers) == 0x2400);

    /// Transform consumed by the world attachment path at 0x169A4C.
    struct EffectSource
    {
        foundry::Padding<0x70> Unknown0; ///< Object header.
        MuzzleTransform Frame;           ///< Four aligned rows ending at the world position.
    };

    /// Scene's effect submission queue.
    struct FireEffects
    {
        static constexpr std::uint32_t Weapon = 0; ///< Character's animated weapon at 0x1DB8AC and 0x176C9F.
        static constexpr std::uint32_t World = 8;  ///< Unattached world transform at 0x176C47.

        foundry::Padding<0x3458> Unknown0; ///< Requests and particle templates.
        std::uint16_t Count;               ///< Up to 32 pending effects at 0x169A30.

        /// Adds a named effect to the queue.
        ///
        /// @note ESI is the queue. The arguments are the resource key, source, transform mode and
        ///       locator. Mode 1 copies the source transform. Weapon takes a live character as its
        ///       source and follows its weapon until the effect ends or the actor is released. Ret 0x14.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<FireEffects>>, std::uint64_t, GPointer<const EffectSource>, std::uint32_t, std::uint32_t)>::Resolved Emit;
    };

    /// One live particle effect, before billboard generation and visibility tests.
    /// @note USA 0x16FE10 updates the layers at the given world position.
    struct ParticleEffect
    {
        foundry::Padding<0x50> Unknown0;         ///< Layer state.
        std::array<float, 4> Position;           ///< World origin.
        GPointer<const char> Definition;         ///< Template beginning with its fixed-width name.
        float Start;                             ///< World time at creation, subtracted from the simulation clock at USA 0x16FE21.
        foundry::Padding<0x70 - 0x68> Unknown68; ///< Playback state.
    };

    /// One effect placed by a level unit.
    /// @note USA 0x177F55 tests the definition before calling the common update.
    struct PlacedEffect
    {
        foundry::Padding<0xB0> Unknown0;            ///< Placement data.
        ParticleEffect Effect;                      ///< Current instance.
        foundry::Padding<0x130 - 0x120> Unknown120; ///< Restart state.
    };

    /// Resident placements in one streaming slot.
    struct UnitEffects
    {
        GPointer<const PlacedEffect> Instances; ///< Contiguous unit data.
        std::uint8_t Count;                     ///< Number of placements.
        foundry::Padding<3> Unknown5;           ///< Unmapped flags.

        /// Stops the layers of a unit's placed effects and clears the matching entry.
        ///
        /// @note USA 0x1EB368 passes two consecutive entries in ECX and the unit's
        ///       instance pointer in EDX. 0x163C78 searches by address with a plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<UnitEffects>>, InRegister<bjit::guest::Register::EDX, GPointer<const PlacedEffect>>)>::Resolved Detach;
    };

    static_assert(sizeof(ParticleEffect) == 0x70 && offsetof(ParticleEffect, Definition) == 0x60);
    static_assert(offsetof(ParticleEffect, Position) == 0x50 && offsetof(ParticleEffect, Start) == 0x64);
    static_assert(sizeof(PlacedEffect) == 0x130 && offsetof(PlacedEffect, Effect) == 0xB0);
    static_assert(sizeof(UnitEffects) == 8 && offsetof(UnitEffects, Count) == 4);

    /// Camera-dependent effect updated at USA 0x168A30.
    struct CameraBlur
    {
        std::array<float, 4> Direction;  ///< Most recent camera sample.
        std::array<float, 4> Projection; ///< Screen coordinates at 0x173D66.
        float Intensity;                 ///< Effect enabled above 1/128 at 0x173C4E.

        /// Advance the camera sample even if presentation is saturated.
        /// @note USA 0x173C41 calls 0x168A30 with the history in ESI. Plain ret at 0x168D15.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<CameraBlur>>)>::Resolved Update;

        /// USA 0x177D34 passes the state in ECX. Plain ret at 0x175B7F.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<CameraBlur>>)>::Resolved Draw;
    };

    static_assert(offsetof(CameraBlur, Projection) == 0x10 && offsetof(CameraBlur, Intensity) == 0x20);

    /// Textured effect after camera blur at USA 0x178CE6.
    struct EffectQuad
    {
        MuzzleFlash Flash;             ///< First-person firing state read at USA 0x16B1F9.
        foundry::Padding<4> UnknownCC; ///< Alignment before the tracer list.

        /// Weapon effect setup during level load. USA 0x1685D4 passes the quad in ESI. AL is one at the plain return at 0x161E28.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<EffectQuad>>)>::Resolved Initialize;
        /// Texture name shared by the two reflective programs at USA 0x1715CC and 0x171883.
        FOUNDRY_API static GPointer<const char>::Resolved ReflectionName;
        /// Lighting enabled around the viewmodel at USA 0x1EE976 and 0x1EEB26.
        FOUNDRY_API static GPointer<const std::uint8_t>::Resolved Illuminated;

        /// USA 0x16B1E0 reads the effect from ESI and returns without stack arguments.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<EffectQuad>>)>::Resolved Draw;
    };

    /// Scene effects passed to the drawing routine at USA 0x178C80.
    struct SceneEffects
    {
        foundry::Padding<0x2D020> Unknown0;                                     ///< Particle pools.
        SparkSystem Sparks;                                                     ///< Trail emitters at USA 0x178C93.
        foundry::Padding<0x4E1F0 - 0x2D020 - sizeof(SparkSystem)> Unknown33030; ///< Other effects.
        EffectQuad Quad;                                                        ///< Final textured quad.
        Tracers Streaks;                                                        ///< Tracer list at 0x1DC4EB.
        foundry::Padding<0x53EA0 - 0x506C0> Unknown506C0;                       ///< Other effects.
        Glass Windows;                                                          ///< Breakable panes at USA 0x178C88.
        foundry::Padding<0x65690 - 0x53EA0 - sizeof(Glass)> Unknown65664;       ///< Target selection.
        FireEffects Fire;                                                       ///< Muzzle effects at 0x1DB8FD.
        foundry::Padding<0x82B10 - 0x65690 - sizeof(FireEffects)> Unknown68AEA; ///< Transient particle storage.
        std::array<UnitEffects, 2> Units;                                       ///< Placements registered at 0x1EB66A and updated at 0x17810D.
        foundry::Padding<0x830A0 - 0x82B20> Unknown82B20;                       ///< Other effects.
        std::array<float, 4> Colour;                                            ///< Current full-screen colour.
        float Blend;                                                            ///< Blend amount reset at 0x1327BE.
        foundry::Padding<0x20> Unknown830B4;                                    ///< Interpolation state.
        std::uint32_t ScreenEffect;                                             ///< Mode of the screen effect at 0x830A0.

        std::uint32_t Previous; ///< Previous effect mode.

        foundry::Padding<4> Unknown830DC; ///< Alignment before the camera history.
        CameraBlur Blur;                  ///< Camera-dependent blur at USA 0x177D28.

        /// Main scene effect submission at USA 0x1EEAFC. Returns with ret 4 at 0x178CEF.
        FOUNDRY_API static GFunction<void(GPointer<SceneEffects>)>::Resolved Draw;

        /// Scene effects selected by the level (0x13279C).
        FOUNDRY_API static GPointer<GPointer<SceneEffects>>::Resolved Current;
        /// Colour table's neutral entry restored at 0x1327A7.
        FOUNDRY_API static GPointer<const std::array<float, 4>>::Resolved Neutral;

        /// @return Whether the weapon and arms are drawn after the world has been blurred.
        /// @note USA 0x1EE955 skips the early draw of Display::Viewmodel for mode 1 alone.
        ///       The matching test at 0x1EEB06 then submits the same list at 0x1EEB2B.
        bool IsViewmodelDeferred() const noexcept
        {
            return ScreenEffect == 1;
        }
    };

    static_assert(offsetof(EffectSource, Frame) == 0x70 && offsetof(FireEffects, Count) == 0x3458);
    static_assert(offsetof(SceneEffects, Sparks) == 0x2D020 && offsetof(SceneEffects, Quad) == 0x4E1F0);
    static_assert(offsetof(SceneEffects, Windows) == 0x53EA0 && offsetof(SceneEffects, Blur) == 0x830E0);
    static_assert(offsetof(SceneEffects, Streaks) == 0x4E2C0 && offsetof(SceneEffects, Fire) == 0x65690);
    static_assert(offsetof(SceneEffects, Units) == 0x82B10);
    static_assert(offsetof(SceneEffects, Colour) == 0x830A0 && offsetof(SceneEffects, ScreenEffect) == 0x830D4 && offsetof(SceneEffects, Previous) == 0x830D8);
}
