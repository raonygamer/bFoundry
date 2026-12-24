#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/keyboard/KeyboardMapping.hpp>

#include <chrono>
#include <mutex>
#include <optional>

namespace foundry::input
{
    /// The keyboard and mouse as the console's first controller: the bindings, and the keys that work the menus,
    /// Enter and Space to confirm, Backspace and the right button to go back and the arrows to move. Thread-safe.
    class FOUNDRY_API KeyboardPad
    {
    public:
        /// Combines fixed menu controls with configurable actions.
        ///
        /// @param desktopKeys Borrowed desktop key state.
        /// @param keyboardMapping Borrowed layout used for gameplay and release checks.
        KeyboardPad(const DesktopKeys& desktopKeys, const KeyboardMapping& keyboardMapping) noexcept;

        /// Supplies physical keys to mod actions before combining the controller reports.
        ///
        /// @return Borrowed desktop source.
        const DesktopKeys& GetKeys() const noexcept
        {
            return keys;
        }

        /// Applies fixed menu keys, pause latching and synthetic clicks to the current bindings.
        ///
        /// @param playing Whether the camera is consuming relative motion.
        /// @param menu Whether the front end is accepting menu input.
        /// @param typing Whether text entry restricts normal bindings.
        /// @return First-port contribution, empty while awaiting key release.
        KeyboardSample Sample(bool playing, bool menu, bool typing);

        /// Samples the title's controls after context-sensitive mod actions.
        ///
        /// @param playing Whether the camera consumes relative motion.
        /// @param menu Whether a menu is active.
        /// @param typing Whether text entry is active.
        /// @param consumed Physical keys owned by active mod bindings.
        /// @return Combined desktop report for BLACK.
        KeyboardSample Sample(bool playing, bool menu, bool typing, const KeyMask& consumed);

        /// @return Desktop bindings shared with the action resolver.
        const KeyboardMapping& GetMapping() const noexcept
        {
            return mapping;
        }

        /// @param playing Whether to use relative pointer controls.
        /// @param menu Whether the title is navigating menus.
        /// @param typing Whether a text field owns input.
        /// @param actions Resolved desktop actions, or no value to sample menu controls.
        /// @return Console input after applying focus and menu routing.
        KeyboardSample Resolved(bool playing, bool menu, bool typing, std::optional<std::uint32_t> actions);

        /// Lets go of everything until every key is released, as when the window loses the focus with keys held.
        void Suspend();

        /// Checks whether suspended input has been released.
        ///
        /// @return True after all keys are up and input can resume.
        bool IsReady() const;

        /// Holds confirm for a tap, as a click on a menu's choice does.
        void TapConfirm();

    private:
        /// What the pause key does held: it pauses in play and backs out of a menu, kept from when it went down,
        /// so that a pause it opens does not close at once.
        enum class PauseAction
        {
            Released, ///< Next press will choose its behavior from the current page.
            Start,    ///< Open the pause menu from gameplay.
            Back      ///< Back out of a menu while the key remains down.
        };

        /// Keeps one interpretation of pause until release so opening a menu cannot immediately close it.
        ///
        /// @param sample Report updated in place.
        /// @param menu Whether the current page accepts back.
        void ApplyPause(KeyboardSample& sample, bool menu);

        const DesktopKeys& keys;                                 ///< Source of fixed menu controls.
        const KeyboardMapping& mapping;                          ///< User bindings and their current state.
        mutable std::mutex mutex;                                ///< Protects suspension, pause latching and confirm deadlines.
        bool waitForRelease = false;                             ///< Suppress input until a neutral report.
        PauseAction pause = PauseAction::Released;               ///< Behavior selected when the pause key went down.
        std::chrono::steady_clock::time_point confirmUntil = {}; ///< End of the simulated menu confirmation press.
    };
}
