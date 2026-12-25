#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Muzzle.hpp>

#include <cstddef>
#include <cstdint>

namespace black
{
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

    /// Scene effects passed to the drawing routine at USA 0x178C80.
    struct SceneEffects
    {
        foundry::Padding<0x4E2C0> Unknown0;                                     ///< Particle pools.
        Tracers Streaks;                                                        ///< Tracer list at 0x1DC4EB.
        foundry::Padding<0x65690 - 0x4E2C0 - sizeof(Tracers)> Unknown4F4D2;     ///< Other effects.
        FireEffects Fire;                                                       ///< Muzzle effects at 0x1DB8FD.
        foundry::Padding<0x830A0 - 0x65690 - sizeof(FireEffects)> Unknown68AEA; ///< Remaining particle storage.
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
    static_assert(offsetof(SceneEffects, Colour) == 0x830A0 && offsetof(SceneEffects, ScreenEffect) == 0x830D4 && offsetof(SceneEffects, Previous) == 0x830D8);
}
