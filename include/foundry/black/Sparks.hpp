#pragma once

#include <foundry/black/DrawTexture.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace black
{
    /// Authored spark effect. USA 0x16C9C7 reads gravity and 0x16CCB4 normalizes trail time.
    struct SparkDefinition
    {
        foundry::Padding<0x40> Unknown0;           ///< Texture name.
        std::array<std::array<float, 4>, 4> Tints; ///< RGB and intensity for each layer.
        foundry::Padding<0x10> Unknown80;          ///< Layer lifetimes copied into the emitter.
        float Gravity;                             ///< Vertical acceleration.
        foundry::Padding<4> Unknown94;             ///< Simulation coefficient.
        float HalfWidth;                           ///< Eye-space distance from the centre line.
        float Duration;                            ///< Time span mapped across the texture.
        std::array<float, 4> UV;                   ///< Opposite corners of the texture rectangle.
    };

    /// The fourth lanes describe the second vertical trajectory at USA 0x16D06D.
    struct SparkMotion
    {
        std::array<float, 4> Origin;   ///< Initial position.
        std::array<float, 4> Velocity; ///< Initial velocity.
    };

    /// USA 0x16CFB3 indexes birth times independently of the four motion records.
    struct SparkGroup
    {
        std::array<float, 4> Birth;           ///< Simulation timestamps.
        std::array<SparkMotion, 4> Particles; ///< Kinematic parameters in birth slot order.
    };

    /// One circular pool of particles at USA 0x16CF67.
    struct SparkLayer
    {
        GPointer<const SparkGroup> Groups; ///< Groups of four lanes.
        std::int32_t Count;                ///< Number of lanes allocated.
        foundry::Padding<4> Unknown8;      ///< Writer state.
        float Lifetime;                    ///< Age at which a particle expires.
        float LastSpawn;                   ///< Most recent birth in the layer.
    };

    /// One effect instance at the 144-byte stride selected by USA 0x16FC69.
    struct SparkEmitter
    {
        foundry::Padding<4> Unknown0;               ///< Simulation state.
        GPointer<const SparkDefinition> Definition; ///< Shared appearance.
        GPointer<const DrawTexture> Texture;        ///< Sprite sheet.
        std::array<SparkLayer, 4> Layers;           ///< Independent emission rates.
        foundry::Padding<0x90 - 0x5C> Unknown5C;    ///< Remaining simulation state.
    };

    /// The active spark system supplied in EDI at USA 0x178C99.
    struct SparkSystem
    {
        foundry::Padding<0x6004> Unknown0;     ///< Simulation storage.
        GPointer<const SparkEmitter> Emitters; ///< Contiguous emitter records.
        foundry::Padding<4> Unknown6008;       ///< Pool bookkeeping.
        std::uint16_t Count;                   ///< Number of effects at USA 0x16FC4F.

        /// Draw the trails and restore render state. The tail call at USA 0x16FC81 returns without stack arguments.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<const SparkSystem>>)>::Resolved Draw;
    };

    static_assert(offsetof(SparkDefinition, Tints) == 0x40 && offsetof(SparkDefinition, Gravity) == 0x90 && offsetof(SparkDefinition, HalfWidth) == 0x98 && offsetof(SparkDefinition, UV) == 0xA0);
    static_assert(sizeof(SparkMotion) == 32 && sizeof(SparkGroup) == 144 && offsetof(SparkGroup, Particles) == 16);
    static_assert(sizeof(SparkLayer) == 20 && offsetof(SparkLayer, Lifetime) == 12);
    static_assert(sizeof(SparkEmitter) == 144 && offsetof(SparkEmitter, Layers) == 12);
    static_assert(offsetof(SparkSystem, Emitters) == 0x6004 && offsetof(SparkSystem, Count) == 0x600C);
}
