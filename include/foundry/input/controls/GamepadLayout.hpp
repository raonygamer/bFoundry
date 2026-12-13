#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace foundry::input
{
    /// Which of the controller's sixteen buttons each of the game's actions reads, by the console's controller's
    /// order: 0 to 7 the analog buttons, A, B, X, Y, Black, White and the triggers, then the digital ones by bit,
    /// the pad's up, down, left and right, Start, Back and the sticks' clicks. Each action names its button by a
    /// digit of Buttons.
    struct GamepadLayout
    {
        /// Serialized button digits in default action order.
        static constexpr std::string_view Buttons = "0123456789abcdef";
        static constexpr std::size_t Count = Buttons.size(); ///< Number of assignable actions and physical buttons.

        /// One physical digit per action, initially the identity permutation.
        std::array<char, Count> Keys = { '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f' };

        /// Decodes an assigned button.
        ///
        /// @param action Action in console report order.
        /// @return Physical index, -1 for an invalid action or the original index for an unknown digit.
        std::int32_t Physical(std::int32_t action) const noexcept
        {
            if (action < 0 || static_cast<std::size_t>(action) >= Count)
            {
                return -1;
            }
            const std::size_t index = Buttons.find(Keys[action]);
            return index == std::string_view::npos ? action : static_cast<std::int32_t>(index);
        }

        /// Finds which action reads a physical control.
        ///
        /// @param physical Physical index in console report order.
        /// @return Action index or -1 for an invalid or unassigned button.
        std::int32_t Action(std::int32_t physical) const noexcept
        {
            if (physical < 0 || static_cast<std::size_t>(physical) >= Count)
            {
                return -1;
            }
            const auto key = std::ranges::find(Keys, Buttons[physical]);
            return key == Keys.end() ? -1 : static_cast<std::int32_t>(key - Keys.begin());
        }

        /// Tests whether remapping is redundant.
        ///
        /// @return True for the identity assignment.
        bool IsOriginal() const noexcept
        {
            return std::ranges::equal(Keys, Buttons);
        }

        /// Exposes the persisted permutation.
        ///
        /// @return View into Keys, valid while this layout lives.
        std::string_view GetText() const noexcept
        {
            return { Keys.data(), Keys.size() };
        }
    };

    /// An options screen's capture of the button for an action: armed once nothing is held, finishing once a
    /// button is pressed or Escape cancels, and done once that is let go.
    struct GamepadCapture
    {
        bool Armed = false;     ///< All buttons have been released since capture began.
        bool Finishing = false; ///< Waiting for release after a press or cancellation.
        bool Done = false;      ///< The menu can resume normal navigation.
    };
}
