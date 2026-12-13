#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/keyboard/KeyboardMapping.hpp>

#include <chrono>
#include <mutex>

namespace foundry::input
{
    // The keyboard and mouse as the console's first controller: the bindings, and the keys
    // that work the menus, Enter and Space to confirm, Backspace and the right button to go
    // back and the arrows to move. Thread-safe.
    class FOUNDRY_API KeyboardPad
    {
    public:
        KeyboardPad(const DesktopKeys& desktopKeys, const KeyboardMapping& keyboardMapping) noexcept;

        KeyboardSample Sample(bool playing, bool menu, bool typing);

        // Lets go of everything until every key is released, as when the window loses the
        // focus with keys held.
        void Suspend();

        // Whether nothing waits for keys to be released.
        bool IsReady() const;

        // Holds confirm for a tap, as a click on a menu's choice does.
        void TapConfirm();

    private:
        // What the pause key does held: it pauses in play and backs out of a menu, kept from
        // when it went down, so that a pause it opens does not close at once.
        enum class PauseAction
        {
            Released,
            Start,
            Back
        };

        void ApplyPause(KeyboardSample& sample, bool menu);

        const DesktopKeys& keys;
        const KeyboardMapping& mapping;
        mutable std::mutex mutex;
        bool waitForRelease = false;
        PauseAction pause = PauseAction::Released;
        std::chrono::steady_clock::time_point confirmUntil = {};
    };
}
