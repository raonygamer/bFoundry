#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    /// Fits and draws UTF-8 text in its node's slot with optional wrapping. Editing the component requests
    /// layout.
    struct FOUNDRY_API Text
    {
        std::string Value = {}; ///< Owned UTF-8 text, empty to omit drawing.
        float Size = 32.f;      ///< Font size and baseline spacing in node units.
        /// Text colour before inherited adjustments.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Point Align = {};    ///< Horizontal and vertical alignment from zero to one.
        bool Shadow = false; ///< Whether to request a text shadow.
        /// A font of the game's, by its title-memory address, 0 for the 2D drawing's own, or one of the
        /// runtime's.
        TextFont Font = {};
        /// Positive wrapping width and intrinsic node width, or zero for one line.
        ///
        /// @note BLACK's wrapping fields at 0xD7760 advance by Size at line feeds or word boundaries. Overlong
        ///       words occupy a line alone. Each line is aligned by Align.X and trailing spaces and carriage
        ///       returns are dropped.
        float WrapWidth = 0.f;
        /// Where above 0, the lines whose top falls below it are not drawn, as a field's height cuts them.
        float MaxHeight = 0.f;
        /// Fit a single line to its capital band for alignment beside artwork. Wrapping disables this mode.
        bool Capitals = false;

        /// Breaks the field into lines for paging or scrolling using the same metrics as drawing.
        ///
        /// @param tree Tree providing the text measurement service.
        /// @return Views into Value before vertical clipping, empty if measurement is unavailable.
        std::vector<std::string_view> GetLines(const NodeTree& tree) const;
        /// Measures the text against the current surface.
        ///
        /// @param tree Tree containing the component.
        /// @return Single-line metrics or wrapped width and visible height. Without metrics the single-line width
        ///         or wrapped height is zero.
        Point ContentSize(const NodeTree& tree) const;
        /// Aligns the visible lines, optionally using the capital band for a single line.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
