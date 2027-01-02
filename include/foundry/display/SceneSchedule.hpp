#pragma once

#include <foundry/graphics/FilterStack.hpp>

namespace foundry::display
{
    /// Native views grouped by the lifetime of BLACK's simulation and camera inputs.
    class FOUNDRY_API SceneSchedule
    {
    public:
        /// Live inputs in the order produced by the main scene driver.
        enum Input : std::uint32_t
        {
            MainCamera,     ///< Visibility and environment are ready.
            Geometry,       ///< After depth-tested world guides, before the particle update.
            Reflection,     ///< Temporary reflected camera, when water is visible.
            RestoredCamera, ///< Main camera and animated water texture.
            Contacts,       ///< Projected shadow receivers.
            Grass,          ///< Per-unit visibility and wind, consumed before reuse.
            Details,        ///< Impact groups, cartridges and late world list.
            Effects,        ///< Dynamic effects and particle queues before consumption.
            CameraMotion,   ///< Updated blur projection and flash.
            Foreground,     ///< Screen tint and final first-person content.
            Count           ///< Number of distinct input lifetimes.
        };

        /// Finish filtering the secondary camera before restoring the main view.
        static constexpr Identifier ResolveReflection = Identifier("foundry:resolve_reflection");
        /// Resolve emission and optional halo to temporal history.
        static constexpr Identifier ResolveGlow = Identifier("foundry:resolve_glow");
        /// Blend history over the completed particle view.
        static constexpr Identifier CompositeGlow = Identifier("foundry:composite_glow");
        /// Apply the current camera projection to the lit scene.
        static constexpr Identifier CameraBlur = Identifier("foundry:camera_blur");

        /// Resolve scene colour and publish optional outputs before any interface work.
        static constexpr Identifier Interface = Identifier("foundry:interface");

        /// Compile both first-person variants before recording begins.
        /// @param filters Shared graph registry for this scene.
        explicit SceneSchedule(graphics::FilterStack& filters);
        /// @param deferred Whether the weapon must remain sharp after scene blur.
        /// @param input Currently live simulation inputs.
        /// @return Ordered native operations, with exactly one first-person slot per picture.
        std::span<const Identifier> Get(bool deferred, Input input) const noexcept;

    private:
        graphics::FilterStack& registry; ///< Holds both first-person variants and their extensions.
    };
}
