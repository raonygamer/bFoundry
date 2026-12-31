#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Physics.hpp>

namespace foundry::game
{
    /// The shortest rotation between two bone directions.
    struct FOUNDRY_API Swing
    {
        /// @param from Direction in the original pose.
        /// @param to Direction in the corrected pose.
        /// @return False if there is no well-defined shortest rotation.
        bool Fit(black::Vector3 from, black::Vector3 to) noexcept;

        /// @param axis One basis vector of the original joint.
        /// @return Rotated basis vector.
        black::Vector3 Apply(black::Vector3 axis) const noexcept;

    private:
        black::Vector3 cross = {}; ///< Axis scaled by the sine of the rotation.
        float factor = 0;          ///< Reciprocal of one plus the cosine.
    };

    /// Two fixed lengths and a preferred direction for the elbow or knee.
    struct FOUNDRY_API Limb
    {
        black::Vector3 Hinge = {}; ///< Solved elbow or knee.
        black::Vector3 End = {};   ///< Reachable wrist or ankle.
        Swing Upper;               ///< Rotation at the shoulder or hip.
        Swing Lower;               ///< Rotation applied to the lower bone in character space.

        /// @param root Shoulder or hip position.
        /// @param hinge Original elbow or knee position.
        /// @param end Original wrist or ankle position.
        /// @param destination Desired hand or foot location.
        /// @param pole Direction in which the limb should bend.
        /// @return Whether both rotations and the reachable endpoint were found.
        bool Reach(black::Vector3 root, black::Vector3 hinge, black::Vector3 end, black::Vector3 destination, black::Vector3 pole) noexcept;
    };
}
