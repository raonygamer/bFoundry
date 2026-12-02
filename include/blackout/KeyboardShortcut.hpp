#pragma once

namespace blackout
{
    // First press in the focused window, after key capture. Key is a physical binding code.
    struct KeyboardShortcut
    {
        bool (*Press)(int key);

        bool press(int key) const
        {
            return Press(key);
        }
    };

    inline constexpr char KeyboardShortcutPrefix[] = "input.keyboard.shortcut.";
}
