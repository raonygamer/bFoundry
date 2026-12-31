#pragma once

#include <foundry/black/Muzzle.hpp>
#include <foundry/game/Kinematics.hpp>

#include <optional>
#include <span>

namespace foundry::game
{
    /// Move an animated soldier toward a displaced viewpoint without losing its original stride.
    /// All positions and rotations are in character space. Physics and the native palette stay untouched.
    struct FOUNDRY_API Posture
    {
        /// A rigid adjustment for a model attached to a section of the body.
        struct FOUNDRY_API Motion
        {
            Swing Rotation;             ///< Change in the section's orientation.
            black::Vector3 Before = {}; ///< Original joint centre.
            black::Vector3 After = {};  ///< Adjusted joint centre.

            /// @param point Original position in character space.
            /// @return Adjusted position with the original distance from the centre.
            black::Vector3 Move(black::Vector3 point) const noexcept;

            /// @param frame Local joint or attachment to carry along with this section.
            void Apply(black::MuzzleTransform& frame) const noexcept;
        };

        Motion Hips;  ///< Weight transfer at the pelvis.
        Motion Chest; ///< Shoulder line, arms and held equipment.
        Motion Head;  ///< Neck compensation for the eye and helmet.

        /// @param pose Writable copy of the soldier's model-space skin.
        /// @param joints Logical joint indices in WeaponBones order.
        /// @param displacement Horizontal eye movement in metres, relative to the animated head.
        /// @return Motions for attached models. A centred, collapsed or invalid pose stays unchanged.
        static std::optional<Posture> Follow(std::span<black::MuzzleTransform> pose, std::span<const std::int32_t> joints, black::Vector3 displacement) noexcept;
    };
}
