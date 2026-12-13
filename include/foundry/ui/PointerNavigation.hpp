#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/FocusGraph.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace foundry::ui
{
    class ClipGeometry;

    /// Turns hover, clicks, slider drags and wheel movement into one menu press at a time.
    ///
    /// @note Call on the title's thread from the front end update. Focus follows the same ActionScript links as
    ///       pad input.
    class FOUNDRY_API PointerNavigation
    {
    public:
        /// How far right of its own place a clip is drawn, in stage units.
        using DrawnOffset = std::function<float(GPointer<const apt::CIH>)>;

        /// Discards the pending destination and its menu, retaining the last pointer position.
        void Reset() noexcept;

        /// Accounts for menus drawn away from their clip positions.
        ///
        /// @note Install before the title runs.
        /// @param offset Stored callback for rightward displacement in stage units, empty for none.
        void SetDrawnOffset(DrawnOffset offset)
        {
            drawnOffset = std::move(offset);
        }

        /// Advances focus toward the pointer, applies a click or drag, then considers the wheel.
        ///
        /// @param geometry Measures visible clips on the stage.
        /// @param x Horizontal pointer position on the stage.
        /// @param y Vertical pointer position on the stage.
        /// @param down Whether the primary button is held for slider input.
        /// @param click Whether the primary button was just pressed.
        /// @param wheel Signed wheel motion, positive for up.
        /// @param padActive Cancel pointer navigation because the pad supplied a press.
        /// @return The next press, or None if idle, missing focus or yielding to pad input.
        black::MenuInput Update(ClipGeometry& geometry, float x, float y, bool down, bool click, std::int32_t wheel, bool padActive);

    private:
        /// Destination retained across frames while the menu walks its focus links.
        struct Target
        {
            GPointer<apt::Value> Button;                      ///< Row to focus first, null if there is no target.
            GPointer<apt::Value> Choices;                     ///< List or mission map containing the selected value.
            GPointer<apt::Value> Value;                       ///< Specific value to reach after focusing the row.
            black::MenuInput Action = black::MenuInput::None; ///< Final press to issue once the destination is reached.
        };

        /// Tests choices, arrows, sliders and rows, then the mission map on a click.
        ///
        /// @note The movie exposes map points through MyMap. Pages without row clips accept a click anywhere.
        /// @param geometry Measures visible clips on the stage.
        /// @param drawn Optional correction from clip placement to drawn position.
        /// @param buttons Reachable buttons starting at the current focus.
        /// @param x Horizontal pointer position on the stage.
        /// @param y Vertical pointer position on the stage.
        /// @param click Whether the primary button was just pressed.
        /// @return Focus destination and any deferred action, empty on a miss.
        static Target Hit(ClipGeometry& geometry, const DrawnOffset& drawn, const FocusGraph& buttons, float x, float y, bool click);
        /// Follows one focus link and clears a completed or unreachable target.
        ///
        /// @param buttons Reachable buttons starting at the current focus.
        /// @return Next directional press, final action or None.
        black::MenuInput Advance(const FocusGraph& buttons);

        GPointer<apt::Value> list; ///< MyMenu identity used to discard a target after page changes.
        float previousX = 0.f;     ///< Last sampled horizontal stage coordinate.
        float previousY = 0.f;     ///< Last sampled vertical stage coordinate.
        Target target;             ///< Pending focus path and final press.
        DrawnOffset drawnOffset;   ///< Horizontal correction applied before hit testing.
    };
}
