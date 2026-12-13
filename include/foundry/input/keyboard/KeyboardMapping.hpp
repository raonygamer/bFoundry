#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/keyboard/KeyboardLayout.hpp>

#include <runner/Input.hpp>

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

    // What the keys press, as the console's controller.
    struct KeyboardSample
    {
        runner::ControllerPad Pad;
        // The pause key is held.
        bool Pause = false;
        // A key bound to the controller is held.
        bool Used = false;
        // The key that hides the HUD is held, while no text is typed.
        bool HideHUD = false;
    };

    // The keys bound to each action, two at most, in the settings' "keys" section. Read on
    // any thread; changed by the options menu, which saves them.
    class FOUNDRY_API KeyboardMapping
    {
    public:
        KeyboardMapping(const DesktopKeys& desktopKeys, const KeyboardSettings& keyboardSettings, Settings& settingsFile);

        // Whether a key bound to anything is held.
        bool IsAnyHeld() const;

        // What the keys press: playing, the view turns with the mouse; in a menu, Delete
        // does nothing and the mouse's wheel works the menu; while text is typed, only pause
        // does.
        KeyboardSample Sample(bool playing, bool menu, bool typing) const;

        // Whether key is bound to the action with id.
        bool IsBound(std::string_view id, KeyCode key) const;

        // The keys bound to Actions[action], as the user's keyboard labels them,
        // comma-separated.
        std::string Labels(std::size_t action) const;

        // The first key bound to the controller's button, as its prompts show it.
        std::string ButtonKey(std::int32_t button) const;

        // Binds key to the action's slot, 0 or 1, moving it off the other; 0 clears the slot.
        void Change(std::size_t action, KeyCode key, std::int32_t slot);
        // Unbinds the action.
        void Clear(std::size_t action);
        void Reset();

        // Grows as the bindings change.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_relaxed);
        }

    private:
        using Keys = std::vector<KeyCode>;
        using Layout = std::array<Keys, KeyboardLayout::ActionCount>;

        static Keys Parse(std::string_view list);
        static Layout GetDefaults();
        std::string Join(const Keys& actionKeys, bool labelled) const;
        void Store(std::size_t action, Keys actionKeys);
        std::shared_ptr<const Layout> GetSnapshot() const;
        void Publish(std::shared_ptr<const Layout> replacement);

        const DesktopKeys& keys;
        const KeyboardSettings& settings;
        Settings& file;
        // Readers take the layout under a lock of their own, not as an atomic shared_ptr, which
        // not every standard library has (Android's libc++ lacks it).
        mutable std::mutex layoutMutex;
        std::shared_ptr<const Layout> layout;
        std::mutex edit;
        std::atomic<std::uint64_t> revision = 0;
    };
}
