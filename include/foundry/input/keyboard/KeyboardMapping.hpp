#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/ModAction.hpp>
#include <foundry/input/keyboard/KeyboardLayout.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    class KeyboardSettings;

    /// What the keys press, as the console's controller.
    struct KeyboardSample
    {
        foundry::host::ControllerPad Pad; ///< Simulated button pressures, digital mask and stick positions.
        /// The pause key is held.
        bool Pause = false;
        /// A key bound to the controller is held.
        bool Used = false;
        /// The key that hides the HUD is held, while no text is typed.
        bool HideHUD = false;
    };

    /// The keys bound to each action, two at most, in the settings' "keys" section. Read on any thread; changed
    /// by the options menu, which saves them.
    class FOUNDRY_API KeyboardMapping
    {
    public:
        /// Loads bindings for every action from the keys section.
        ///
        /// @param desktopKeys Borrowed key state and layout labels.
        /// @param keyboardSettings Borrowed walk speed and keyboard preferences.
        /// @param settingsFile Settings document retained for later edits.
        KeyboardMapping(const DesktopKeys& desktopKeys, const KeyboardSettings& keyboardSettings, Settings& settingsFile);

        /// Checks for input before resuming a suspended keyboard.
        ///
        /// @return True if any currently bound key is down.
        bool IsAnyHeld() const;

        /// Converts held bindings to a pad report, reserving Delete in menus and wheel input outside play.
        ///
        /// @param playing Whether the camera is consuming relative motion.
        /// @param menu Whether the front end is accepting menu input.
        /// @param typing Whether text entry restricts normal bindings.
        /// @return Simulated controls and runtime actions, restricted to pause during typing.
        KeyboardSample Sample(bool playing, bool menu, bool typing) const;

        /// Samples the title's controls after context-sensitive mod actions.
        ///
        /// @param playing Whether the camera consumes relative motion.
        /// @param menu Whether a menu is active.
        /// @param typing Whether text entry is active.
        /// @param consumed Physical keys owned by active mod bindings.
        /// @return Combined desktop report for BLACK.
        KeyboardSample Sample(bool playing, bool menu, bool typing, const KeyMask& consumed) const;

        /// Tests membership in one action's bindings.
        ///
        /// @param id Exact action ID.
        /// @param key Binding code to find.
        /// @return False for an unknown action or unassigned key.
        bool IsBound(std::string_view id, KeyCode key) const;

        /// Formats the bound keys for the current keyboard layout.
        ///
        /// @param action Index in KeyboardLayout::Actions.
        /// @return Comma-separated labels, empty for an invalid or unbound action.
        std::string Labels(std::size_t action) const;

        /// Selects a key for a controller prompt.
        ///
        /// @param button Controller action number.
        /// @return First bound label in capitals or an empty string when unbound.
        std::string ButtonKey(std::int32_t button) const;

        /// Edits one slot and saves the compacted list, removing a duplicate from the other slot. Ignores invalid
        /// indices, unknown keys and mouse bindings for runtime-only actions.
        ///
        /// @param action Index of the action.
        /// @param key New code or zero to clear.
        /// @param slot Zero for the first binding, one for the second.
        void Change(std::size_t action, KeyCode key, std::int32_t slot);

        /// @param action Action to edit.
        /// @param chord Simultaneous controls or an empty chord to clear this alternative.
        /// @param slot Primary (0) or alternate (1).
        /// @return Whether the assignment was valid.
        bool ChangeChord(std::size_t action, KeyChord chord, std::int32_t slot);
        /// @param action Index in the desktop layout.
        /// @param slot Alternative to read.
        /// @return The selected chord, empty for unassigned or out-of-range inputs.
        KeyChord GetChord(std::size_t action, std::size_t slot) const;
        /// @param actions Resolved action bits in KeyboardLayout order.
        /// @param playing Whether the keyboard may turn the camera.
        /// @param typing Whether text input is active.
        /// @return A console pad and runtime shortcuts for these actions.
        KeyboardSample Report(std::uint32_t actions, bool playing, bool typing) const;
        /// Saves an empty binding list, ignoring invalid actions.
        ///
        /// @param action Index in KeyboardLayout::Actions.
        void Clear(std::size_t action);
        /// Publishes defaults and queues all restored settings for saving.
        void Reset();

        /// Detects changes to the published layout.
        ///
        /// @return Counter advanced by edits and resets.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_relaxed);
        }

    private:
        friend class BindingResolver;
        /// Ordered controls bound to one action.
        using Keys = std::vector<KeyChord>;
        /// Complete binding snapshot in action order.
        using Layout = std::array<Keys, KeyboardLayout::ActionCount>;

        /// Splits persisted settings into input codes.
        ///
        /// @param list Comma-separated binding names.
        /// @return Recognized keys in order, skipping unknown names.
        static Keys Parse(std::string_view list);
        /// Resolves the built-in action defaults.
        ///
        /// @return Fresh layout independent of saved settings.
        static Layout GetDefaults();
        /// Serializes bindings for settings or display.
        ///
        /// @param actionKeys Ordered input codes.
        /// @param labelled True to use layout-specific labels.
        /// @return Comma-separated names, empty when unbound.
        std::string Join(const Keys& actionKeys, bool labelled) const;
        /// Updates the settings document and publishes a new layout under the edit lock.
        ///
        /// @param action Valid action index.
        /// @param actionKeys Replacement controls for this action.
        void Store(std::size_t action, Keys actionKeys);
        /// Acquires a stable read view.
        ///
        /// @return Shared ownership of the immutable layout.
        std::shared_ptr<const Layout> GetSnapshot() const;
        /// Replaces the current snapshot without invalidating readers.
        ///
        /// @param replacement Immutable layout for subsequent polls.
        void Publish(std::shared_ptr<const Layout> replacement);

        const DesktopKeys& keys;          ///< Source of physical state and layout-specific labels.
        const KeyboardSettings& settings; ///< Supplies the walking speed multiplier.
        Settings& file;                   ///< Runtime settings backing the bindings.
        /// Readers take the layout under a lock of their own, not as an atomic shared_ptr, which not every
        /// standard library has (Android's libc++ lacks it).
        mutable std::mutex layoutMutex;
        std::shared_ptr<const Layout> layout;    ///< Snapshot currently visible to readers.
        std::mutex edit;                         ///< Serializes multi-step binding changes.
        std::atomic<std::uint64_t> revision = 0; ///< Counter used to refresh cached prompts.
    };
}
