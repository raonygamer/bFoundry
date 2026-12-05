#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/keyboard/KeyboardMapping.hpp>

#include <chrono>
#include <mutex>

namespace blackout::input
{
    // The keyboard and mouse as the console's first controller: the bindings, and the keys
    // that work the menus, Enter and Space to confirm, Backspace and the right button to go
    // back and the arrows to move. Thread-safe.
    class BLACKOUT_API KeyboardPad
    {
    public:
        KeyboardPad(const DesktopKeys& keys, const KeyboardMapping& mapping) noexcept;

        KeyboardSample sample(bool playing, bool menu, bool typing);

        // Lets go of everything until every key is released, as when the window loses the
        // focus with keys held.
        void suspend();

        // Whether nothing waits for keys to be released.
        bool ready() const;

        // Holds confirm for a tap, as a click on a menu's choice does.
        void tapConfirm();

    private:
        // What the pause key does held: it pauses in play and backs out of a menu, kept from
        // when it went down, so that a pause it opens does not close at once.
        enum class PauseAction
        {
            Released,
            Start,
            Back
        };

        void applyPause(KeyboardSample& sample, bool menu);

        const DesktopKeys& m_Keys;
        const KeyboardMapping& m_Mapping;
        mutable std::mutex m_Mutex;
        bool m_WaitForRelease = false;
        PauseAction m_Pause = PauseAction::Released;
        std::chrono::steady_clock::time_point m_ConfirmUntil = {};
    };
}
