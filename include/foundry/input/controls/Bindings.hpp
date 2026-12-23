#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/GamepadLayout.hpp>

#include <functional>
#include <mutex>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    /// The controller's button bindings, in the settings' "controller" section as "controller_layout": the game's
    /// actions moved between buttons. Read on any thread; changed by the options menu.
    class FOUNDRY_API Bindings
    {
    public:
        /// Loads the saved permutation, reverting to the original layout if invalid.
        ///
        /// @param store Borrowed settings document.
        /// @param pressedButton Query for the held GamepadLayout button or -1.
        /// @param captureCancelled Query for cancellation while awaiting a button.
        Bindings(Settings& store, std::function<std::int32_t()> pressedButton, std::function<bool()> captureCancelled);

        /// Captures one consistent set of bindings.
        ///
        /// @return A copy safe to use after concurrent edits.
        GamepadLayout GetLayout() const;

        /// Applies a button permutation, expanding digital presses to full pressure and testing analog input at
        /// 32.
        ///
        /// @param layout Complete physical button assignment.
        /// @param analog Eight pressure values, replaced in action order.
        /// @param buttons Digital mask, replaced in action order.
        static void Remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept;

        /// Waits for release, a fresh physical press and its release.
        ///
        /// @param state State retained between polls until release or cancellation.
        /// @return The pressed physical button once, or -1 while waiting or cancelled.
        std::int32_t TakeButton(GamepadCapture& state);

        /// Advances a capture, swapping and saving the actions on a new press.
        ///
        /// @param state State retained between polls until release or cancellation.
        /// @param action Action index to rebind. An invalid action ends capture.
        void Capture(GamepadCapture& state, std::int32_t action);

        /// Restores the original permutation in memory and queues it for saving.
        void Reset();

    private:
        Settings& settings;                    ///< Document storing controller_layout.
        std::function<std::int32_t()> pressed; ///< Query used once per unfinished capture poll.
        std::function<bool()> cancelled;       ///< Reports when the player wants to abandon capture.
        mutable std::mutex mutex;              ///< Guards layout snapshots and edits.
        GamepadLayout layout;                  ///< Current permutation of the physical buttons.
    };
}
