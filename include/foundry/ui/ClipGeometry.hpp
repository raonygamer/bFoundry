#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

#include <optional>

namespace foundry::ui
{
    /// Where the menus' clips are, as Apt measures them.
    ///
    /// The stage is the menus' movie's space, 640 by 480, whose sides the display widens by
    /// GetStageInset() each.
    ///
    /// @note On the title's thread, from the front end's update or its drawing.
    class FOUNDRY_API ClipGeometry
    {
    public:
        /// Defers allocating a result in title memory until the first measurement.
        ClipGeometry() = default;
        /// Keeps the scratch allocation under a single owner.
        ClipGeometry(const ClipGeometry&) = delete;
        /// Prevents two measurers from freeing the same result.
        ClipGeometry& operator=(const ClipGeometry&) = delete;
        /// Releases the result in title memory if it was allocated.
        ~ClipGeometry();

        /// How far past each side of the stage the display shows.
        ///
        /// @return The inset in stage units: 0 at 4:3.
        static float GetStageInset() noexcept;

        /// Measures a clip's extent in its parent's space, as drawn.
        ///
        /// @param clip The clip to measure.
        /// @return Its extent; invalid (empty) bounds where @p clip is null, the game's measure
        ///     was not found, or title memory for the result could not be allocated.
        apt::Bounds ParentBounds(GPointer<apt::CIH> clip);
        /// Measures a clip's extent in its own space.
        ///
        /// @param clip The clip to measure. Its matrix is set to identity while it is measured,
        ///     then restored.
        /// @return Its extent; invalid bounds as ParentBounds() gives them.
        apt::Bounds LocalBounds(GPointer<apt::CIH> clip);
        /// Measures a clip's extent on the stage, where it and its parents are shown.
        ///
        /// @param clip The clip to measure.
        /// @param ignoreSelf Whether to leave out whether @p clip is shown itself, asking only
        ///     its parents.
        /// @return Its extent on the stage; nothing where @p clip is null, has no extent, is
        ///     hidden or has a hidden parent, or its parents run deeper than the walk allows.
        std::optional<apt::Bounds> StageBounds(GPointer<apt::CIH> clip, bool ignoreSelf = false);

        /// Composes the matrices of a clip's parents.
        ///
        /// @param clip The clip; null gives identity.
        /// @return The matrix from @p clip's parent's space to the stage.
        static apt::Matrix ParentTransform(GPointer<const apt::CIH> clip) noexcept;
        /// Passes bounds through a matrix's linear part, without its translation.
        ///
        /// @param bounds The bounds to transform.
        /// @param matrix The matrix whose scale, rotation and skew apply.
        /// @return The axis-aligned bounds of the transformed box.
        static apt::Bounds Transform(const apt::Bounds& bounds, const apt::Matrix& matrix) noexcept;

    private:
        GPointer<apt::Bounds> result; ///< Title memory the game's measure writes into, allocated on first use.
    };
}
