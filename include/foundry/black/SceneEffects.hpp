#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Muzzle.hpp>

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

        /// Apply the active fog settings at USA 0x16FAB0. Returns with ret 4 at 0x16FC3C.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<const FogSettings>>, InRegister<bjit::guest::Register::EDI, GPointer<const std::array<float, 3>>>, float)>::Resolved Apply;
    };

    static_assert(offsetof(FogSettings, Distance) == 0x10 && offsetof(FogSettings, Color) == 0x20 && offsetof(FogSettings, Density) == 0x30);

    /// Projectile streaks with eighteen active slots, scanned in groups of six at 0x168F20.
    struct Tracers
    {
        foundry::Padding<0x1200> Unknown0;     ///< Geometry storage.
        std::array<std::uint8_t, 18> Lifetime; ///< Set to three on submission at 0x168F94.

        /// Adds a segment to the scene's tracer list.
        ///
        /// @note EDX is the list and BL bypasses culling. Aligned start and end on the stack, ret 8 (0x168FD3).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDX, GPointer<Tracers>>, InRegister<bjit::guest::Register::EBX, std::uint32_t>, GPointer<const Vector4>, GPointer<const Vector4>)>::Resolved Add;
    };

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

    /// Scene effects passed to the drawing routine at USA 0x178C80.
    struct SceneEffects
    {
        foundry::Padding<0x4E2C0> Unknown0;                                     ///< Particle pools.
        Tracers Streaks;                                                        ///< Tracer list at 0x1DC4EB.
        foundry::Padding<0x65690 - 0x4E2C0 - sizeof(Tracers)> Unknown4F4D2;     ///< Other effects.
        FireEffects Fire;                                                       ///< Muzzle effects at 0x1DB8FD.
        foundry::Padding<0x82B10 - 0x65690 - sizeof(FireEffects)> Unknown68AEA; ///< Transient particle storage.
        std::array<UnitEffects, 2> Units;                                       ///< Placements registered at 0x1EB66A and updated at 0x17810D.
        foundry::Padding<0x830A0 - 0x82B20> Unknown82B20;                       ///< Other effects.
        std::array<float, 4> Colour;                                            ///< Current full-screen colour.
        float Blend;                                                            ///< Blend amount reset at 0x1327BE.
        foundry::Padding<0x20> Unknown830B4;                                    ///< Interpolation state.
        std::uint32_t ScreenEffect;                                             ///< Mode of the screen effect at 0x830A0.

        std::uint32_t Previous; ///< Previous effect mode.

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
    static_assert(offsetof(SceneEffects, Streaks) == 0x4E2C0 && offsetof(SceneEffects, Fire) == 0x65690);
    static_assert(offsetof(SceneEffects, Units) == 0x82B10);
    static_assert(offsetof(SceneEffects, Colour) == 0x830A0 && offsetof(SceneEffects, ScreenEffect) == 0x830D4 && offsetof(SceneEffects, Previous) == 0x830D8);
}
