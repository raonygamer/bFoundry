#pragma once

#include <foundry/black/DrawTexture.hpp>

namespace black
{
    /// One simulation slot. USA 0x15B437 multiplies the index by 48 before checking age.
    struct ParticleSeed
    {
        std::array<float, 4> Origin;    ///< Position at emission and birth timestamp.
        std::array<float, 4> Velocity;  ///< Initial velocity and signed spin.
        std::array<float, 4> Variation; ///< Light bias, contrast, diameter and opacity scales.
    };

    /// One block in a live effect. USA 0x175D64 follows Next after submitting the array.
    struct ParticleBlock
    {
        GPointer<const ParticleBlock> Next; ///< Null ends the list.
        foundry::Padding<4> Unknown4;       ///< Simulation bookkeeping.
        std::uint32_t Count;                ///< Particle slots at USA 0x15B3B1.
        GPointer<const ParticleSeed> Seeds; ///< Emission records at USA 0x15B454.
    };

    /// Appearance and motion shared by a chain of particle blocks.
    /// @note USA 0x16DEC0 prepares the camera constants. 0x15B3AA selects one of eight corner routines.
    struct ParticleStyle
    {
        std::array<std::array<float, 4>, 3> Colors; ///< Birth, transition and expiry.
        std::array<std::array<float, 4>, 2> Light;  ///< Shadow and illuminated colours.
        std::array<float, 4> Direction;             ///< World-space light direction.
        GPointer<const DrawTexture> Texture;        ///< Sprite at USA 0x158B73.
        std::uint32_t Mode;                         ///< Billboard and shading selection.
        std::uint32_t Blend;                        ///< Alpha, additive or reverse subtract at USA 0x158B7B.
        std::uint32_t Layer;                        ///< Submission queue selected at USA 0x158DB2.
        float Lifetime;                             ///< Lifetime in seconds.
        float Transition;                           ///< Normalized age at the middle colour and size.
        float Gravity;                              ///< Vertical displacement coefficient.
        float Speed;                                ///< Initial velocity multiplier.
        float Cruise;                               ///< Velocity multiplier after the transition in motion.
        float TravelTime;                           ///< Duration of accelerated travel.
        float Acceleration;                         ///< Quadratic displacement along the initial velocity.
        float TravelOffset;                         ///< Offset at the motion transition.
        std::array<float, 4> Spin;                  ///< Initial and final speeds, transition time and quadratic coefficient.
        float Phase;                                ///< Initial angular displacement.
        std::array<float, 3> Diameters;             ///< Birth, transition and expiry sizes.
        std::array<float, 2> Slope;                 ///< Radial and axial components of the lighting normal.
        float Minimum;                              ///< Minimum projected diameter.
        float Maximum;                              ///< Maximum projected diameter.
        std::array<float, 4> Distances;             ///< Near and far limits, end of fade-in and start of fade-out.
        float Cutoff;                               ///< Minimum opacity before quantization.
        std::uint32_t Flags;                        ///< Depth write, secondary visibility, diagonal scaling and flat shading.
    };

    /// Entry in the material queue at USA 0x175D37.
    struct ParticleGroup
    {
        GPointer<const ParticleStyle> Style; ///< Shared effect parameters.
        GPointer<const ParticleBlock> Head;  ///< First simulation block.
    };

    /// Three world lists and a separate secondary view, each with a maximum of 150 groups.
    /// @note USA 0x158DBF indexes the lists by 150 pointers. 0x175D9B marks consumed lists with -1.
    struct ParticleQueues
    {
        using List = std::array<GPointer<const ParticleGroup>, 150>; ///< One ordered material list.
        std::array<List, 4> Groups;                                  ///< Ordered group pointers at USA 0x2D9540.
        std::array<std::int32_t, 4> Counts;                          ///< Signed lengths at USA 0x2D9EA0.

        /// USA 0x175B80 reads the secondary flag from the stack. Caller cleans up at 0x178CD0.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved Draw;
        /// Published at USA 0x158E00 before grouping the simulation records.
        FOUNDRY_API static GPointer<const float>::Resolved Time;
        /// Direct table filled by USA 0x158DD5 and 0x1599A2.
        FOUNDRY_API static GPointer<ParticleQueues>::Resolved Current;
    };

    static_assert(sizeof(ParticleSeed) == 48 && offsetof(ParticleSeed, Variation) == 32);
    static_assert(sizeof(ParticleBlock) == 16 && offsetof(ParticleBlock, Seeds) == 12);
    static_assert(offsetof(ParticleStyle, Texture) == 0x60 && offsetof(ParticleStyle, Lifetime) == 0x70 && offsetof(ParticleStyle, Spin) == 0x90);
    static_assert(offsetof(ParticleStyle, Diameters) == 0xA4 && offsetof(ParticleStyle, Minimum) == 0xB8 && offsetof(ParticleStyle, Distances) == 0xC0 && offsetof(ParticleStyle, Flags) == 0xD4);
    static_assert(offsetof(ParticleQueues, Counts) == 0x960 && sizeof(ParticleQueues) == 0x970);
}
