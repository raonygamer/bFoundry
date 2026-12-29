#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/BindingResolver.hpp>

#include <memory>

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

        /// @return Physical analog sources for adaptive aim and fire. A dash disconnects an axis.
        GamepadLayout GetTriggerLayout() const;

        /// @param action Title button index.
        /// @return Complete physical combination, zero when unbound.
        ButtonMask GetButtons(std::size_t action) const;
        /// @return Change counter for hint and overlay caches.
        std::uint64_t GetRevision() const;
        /// @param action Console button to assign.
        /// @param buttons Physical inputs pressed together, zero to unbind.
        /// @return Whether the assignment was accepted. Exact duplicates exchange actions.
        bool Change(std::size_t action, ButtonMask buttons);
        /// @return Whether the current layout distinguishes double taps.
        bool HasDoubleTap() const;
        /// @param index Gesture in PadInput order, starting at Tap.
        /// @return Action ID, or empty if no shortcut is bound.
        std::string GetGesture(std::size_t index) const;
        /// @param index Gesture in PadInput order, starting at Tap.
        /// @param id Console button digit, qualified mod action or empty to clear.
        void SetGesture(std::size_t index, std::string_view id);
        /// Removes touch shortcuts without changing the physical button map.
        void ResetGestures();

        /// @param port Controller port index.
        /// @param device Current physical connection ID.
        /// @param keys Desktop state or null when disabled.
        /// @param mapping Local keyboard layout or null.
        /// @param pad Physical report to map to title actions.
        /// @param extra Additional switches and gesture state.
        /// @param enabled Whether the gameplay layer may consume this report.
        /// @return Resolved desktop inputs for the primary player.
        DesktopActions Filter(std::uint32_t port, std::uint32_t device, const DesktopKeys* keys, const KeyboardMapping* mapping, foundry::host::ControllerPad& pad, ButtonMask extra, bool enabled) noexcept;
        /// @param port Title port.
        /// @return Most recent gesture and extra buttons for capture.
        ButtonMask GetExtra(std::uint32_t port) const;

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
        /// Persist the current map. Caller holds mutex.
        void Store();
        /// Storage for the layout and per-port chord state.
        struct State;
        std::shared_ptr<State> data; ///< Assignment snapshot and state for the attached input ports.
    };
}
