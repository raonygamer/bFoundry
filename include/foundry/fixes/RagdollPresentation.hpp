#pragma once

#include <foundry/black/Camera.hpp>
#include <foundry/black/Physics.hpp>

#include <array>
#include <cstddef>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Holds the two display poses borrowed by the title's character draw queue.
    /// The simulation retains its own root, bone matrices and collision bounds.
    class FOUNDRY_API RagdollPresentation
    {
    public:
        /// Starts without title storage. The first active skin creates both draw buffers.
        RagdollPresentation() = default;
        /// Releases the title block after the drawing hooks have been removed.
        ~RagdollPresentation();
        /// A single owner must keep the palette pointers alive through submission.
        RagdollPresentation(const RagdollPresentation&) = delete;
        /// The render queue borrows storage at a stable address.
        RagdollPresentation& operator=(const RagdollPresentation&) = delete;

        /// Validates and installs both draw sites.
        ///
        /// @param hooks Owner removed before destruction.
        /// @return False if the title lacks the character submission path.
        bool Install(HookGroup& hooks);

        /// Forgets the previous level even if its addresses are immediately reused.
        void Reset() noexcept;

        /// Captures the completed skin before the next solve can change its source.
        ///
        /// @param system Level's two slots and their current owners.
        /// @param progress Fraction when the title built this skin, before advancing the clock.
        /// @param stepping Whether to retain this pose as the next starting point.
        void Update(black::PhysicsSystem& system, float progress, bool stepping);

        /// Interpolates a rigid transform with a normalized shortest-arc quaternion blend.
        ///
        /// @param start Previous completed transform.
        /// @param end Current completed transform, including the four non-spatial words.
        /// @param progress Fraction in [0, 1].
        /// @return Render transform with the current row flags.
        static black::CameraMatrix Blend(const black::CameraMatrix& start, const black::CameraMatrix& end, float progress) noexcept;

    private:
        /// USA character remap at 0x1F094B. It contains 25 entries spanning -1 through 24,
        /// with -1 addressing the root directly before the skin and one unused bone.
        struct alignas(16) Pose
        {
            black::CameraMatrix Root;                  ///< Model to world.
            std::array<black::CameraMatrix, 25> Bones; ///< Skin in model space.
        };

        /// Source identity and one previous completed pose per occupied slot.
        struct History
        {
            GPointer<black::Character> Owner;     ///< Character receiving the animation.
            GPointer<black::CameraMatrix> Source; ///< Original palette, excluding the root.
            Pose Previous;                        ///< Last pose before the solver advanced.
            bool Ready;                           ///< A blended pose may be submitted this frame.
        };

        /// @param actor Character being submitted in EDI.
        /// @return Matching pose, or null if this is a normal animated character.
        GPointer<Pose> GetPose(GPointer<black::Character> actor) const noexcept;

        std::array<History, std::tuple_size_v<decltype(black::PhysicsSystem::Ragdolls)>> history = {}; ///< Same indexing as the level.
        GPointer<std::byte> allocation;                                                                ///< Unaligned title heap block.
        GPointer<Pose> poses;                                                                          ///< Aligned queue storage within the block.
    };
}
