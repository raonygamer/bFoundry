#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <optional>

namespace foundry::ui::scene
{
    class Painter;

    /// Marks focus with a translucent box, two vertical bars and horizontal lines extending to the slot edges.
    ///
    /// @note BLACK's ButtonSelector opens over frames 1 through 9. The box grows and fades in from the centre,
    ///       the bars slide toward its ends and the lines close in from across the box. Bar and line thickness
    ///       stay fixed as the slot changes.
    struct FOUNDRY_API ButtonSelector
    {
        /// Opening keyed by PRESS START's ButtonSelector or common's Button_Selector_Animation with its Scan
        /// flash.
        enum class Clip : std::uint8_t
        {
            /// Symmetric opening behind the start prompt.
            PressStart,
            Menu ///< Asymmetric menu opening with a scan on focus changes.
        };

        /// First fully open pose, with frame zero hidden.
        static constexpr float OpenFrame = 9.f;
        /// The Scan's frames, from its first, which shows nothing, to its last.
        static constexpr float ScanFrames = 10.f;

        Clip Movie = Clip::PressStart; ///< Source of opening keyframes.
        /// Opening position from zero to OpenFrame with interpolation between keys.
        float Frame = OpenFrame;
        /// Focus-change flash on the open menu box, invisible at zero and ScanFrames.
        float Scan = 0.f;
        /// Base colour of the expanding background.
        Colour Box = RGBA(0, 0, 0, 0x7F);
        /// Colour of the bars, horizontal lines and scan.
        Colour Lines = { 1.f, 1.f, 1.f, 1.f };
        /// Open width, defaulting to the full slot without room for outer lines.
        std::optional<float> BoxWidth;
        /// Left edge of the open box within the slot, centred by default.
        std::optional<float> BoxLeft;
        /// Width of the vertical strokes.
        ///
        /// @note PRESS START uses one quarter of a 9 by 8 shape across for the bars and down for the lines. The
        ///       menu shape is 8 by 8 with two-unit bars.
        float BarWidth = 2.25f;
        float LineThickness = 2.f; ///< Height of the horizontal strokes in local units.

        /// Fits the interpolated opening to the slot and overlays a scan on an open menu selector.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
