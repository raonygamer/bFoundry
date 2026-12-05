#include <blackout/input/desktop/DesktopKeys.hpp>

#include <blackout/input/controls/ActiveDevice.hpp>

#include <brunner/Input.hpp>

#include <algorithm>
#include <cctype>
#include <iterator>

namespace blackout::input
{
    namespace
    {
        // How long a notch of the wheel holds its key.
        constexpr std::chrono::milliseconds Tap{ 80 };

        struct KeyName
        {
            KeyCode Key;
            std::string_view Name;
        };

        constexpr KeyName Names[] = {
            { keys::LeftButton, "LMB" },
            { keys::RightButton, "RMB" },
            { keys::MiddleButton, "MMB" },
            { keys::BackButton, "Mouse4" },
            { keys::ForwardButton, "Mouse5" },
            { keys::WheelUp, "Wheel Up" },
            { keys::WheelDown, "Wheel Down" },
            { keys::Space, "Space" },
            { keys::Enter, "Enter" },
            { 0x29, "Escape" },
            { keys::Backspace, "Backspace" },
            { 0x2B, "Tab" },
            { keys::Shift, "Shift" },
            { keys::Control, "Ctrl" },
            { keys::Alt, "Alt" },
            { keys::LeftShift, "LShift" },
            { keys::RightShift, "RShift" },
            { keys::LeftControl, "LCtrl" },
            { keys::RightControl, "RCtrl" },
            { keys::LeftAlt, "LAlt" },
            { keys::RightAlt, "RAlt" },
            { 0x39, "CapsLock" },
            { keys::Up, "Up" },
            { keys::Down, "Down" },
            { keys::Left, "Left" },
            { keys::Right, "Right" },
            { 0x49, "Insert" },
            { keys::Delete, "Delete" },
            { 0x4A, "Home" },
            { 0x4D, "End" },
            { 0x4B, "PageUp" },
            { 0x4E, "PageDown" },
            { 0x04, "A" },
            { 0x05, "B" },
            { 0x06, "C" },
            { 0x07, "D" },
            { 0x08, "E" },
            { 0x09, "F" },
            { 0x0A, "G" },
            { 0x0B, "H" },
            { 0x0C, "I" },
            { 0x0D, "J" },
            { 0x0E, "K" },
            { 0x0F, "L" },
            { 0x10, "M" },
            { 0x11, "N" },
            { 0x12, "O" },
            { 0x13, "P" },
            { 0x14, "Q" },
            { 0x15, "R" },
            { 0x16, "S" },
            { 0x17, "T" },
            { 0x18, "U" },
            { 0x19, "V" },
            { 0x1A, "W" },
            { 0x1B, "X" },
            { 0x1C, "Y" },
            { 0x1D, "Z" },
            { 0x27, "0" },
            { 0x1E, "1" },
            { 0x1F, "2" },
            { 0x20, "3" },
            { 0x21, "4" },
            { 0x22, "5" },
            { 0x23, "6" },
            { 0x24, "7" },
            { 0x25, "8" },
            { 0x26, "9" },
            { 0x3A, "F1" },
            { 0x3B, "F2" },
            { 0x3C, "F3" },
            { 0x3D, "F4" },
            { 0x3E, "F5" },
            { 0x3F, "F6" },
            { 0x40, "F7" },
            { 0x41, "F8" },
            { 0x42, "F9" },
            { 0x43, "F10" },
            { 0x44, "F11" },
            { 0x45, "F12" },
            { 0x62, "Numpad0" },
            { 0x59, "Numpad1" },
            { 0x5A, "Numpad2" },
            { 0x5B, "Numpad3" },
            { 0x5C, "Numpad4" },
            { 0x5D, "Numpad5" },
            { 0x5E, "Numpad6" },
            { 0x5F, "Numpad7" },
            { 0x60, "Numpad8" },
            { 0x61, "Numpad9" },
            { 0x57, "NumpadPlus" },
            { 0x56, "NumpadMinus" },
            { 0x55, "NumpadStar" },
            { 0x54, "NumpadSlash" },
            { 0x63, "NumpadPeriod" },
            { 0x58, "NumpadEnter" },
            { 0x35, "Backtick" },
            { 0x2D, "Minus" },
            { 0x2E, "Equals" },
            { 0x2F, "LBracket" },
            { 0x30, "RBracket" },
            { 0x31, "Backslash" },
            { 0x33, "Semicolon" },
            { 0x34, "Quote" },
            { 0x36, "Comma" },
            { 0x37, "Period" },
            { 0x38, "Slash" },
        };

        // What the keys that move with the layout type on a US keyboard.
        struct Typed
        {
            KeyCode Key;
            char Character;
        };

        constexpr Typed USCharacters[] = {
            { 0x2D, '-' },
            { 0x2E, '=' },
            { 0x2F, '[' },
            { 0x30, ']' },
            { 0x31, '\\' },
            { 0x33, ';' },
            { 0x34, '\'' },
            { 0x35, '`' },
            { 0x36, ',' },
            { 0x37, '.' },
            { 0x38, '/' },
        };

        bool sameName(std::string_view a, std::string_view b) noexcept
        {
            return std::ranges::equal(a, b, [](unsigned char x, unsigned char y)
            {
                return std::tolower(x) == std::tolower(y);
            });
        }

        bool letterOrDigit(KeyCode key) noexcept
        {
            return key >= 0x04 && key <= 0x27;
        }
    }

    DesktopKeys::DesktopKeys(brunner::Input& input, const ActiveDevice& device) noexcept :
        m_Input(input),
        m_Device(device)
    {
    }

    KeyCode DesktopKeys::code(std::string_view name) noexcept
    {
        const auto found = std::ranges::find_if(Names, [&](const KeyName& key)
        {
            return sameName(key.Name, name);
        });
        return found != std::end(Names) ? found->Key : 0;
    }

    std::string_view DesktopKeys::name(KeyCode key) noexcept
    {
        const auto found = std::ranges::find(Names, key, &KeyName::Key);
        return found != std::end(Names) ? found->Name : std::string_view();
    }

    bool DesktopKeys::mouse(KeyCode key) noexcept
    {
        return (key >= keys::LeftButton && key <= keys::ForwardButton) || wheel(key);
    }

    std::string DesktopKeys::label(KeyCode key) const
    {
        const std::string_view named = name(key);
        if (named.empty())
        {
            return {};
        }
        const char32_t typed = key < keys::MouseKeys ? m_Input.keyCharacter(static_cast<brunner::KeyPosition>(key)) : 0;
        if (typed <= U' ' || typed >= 0x7F)
        {
            return std::string(named);
        }
        const char character = static_cast<char>(typed);
        if (letterOrDigit(key))
        {
            return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(character))));
        }
        const auto us = std::ranges::find(USCharacters, key, &Typed::Key);
        if (us == std::end(USCharacters) || us->Character == character)
        {
            return std::string(named);
        }
        // A comma would split the list of keys.
        return character == ',' ? std::string(name(0x36)) : std::string(1, character);
    }

    bool DesktopKeys::held(KeyCode key) const noexcept
    {
        if (wheel(key))
        {
            const Clock::rep notch = m_Notches[key == keys::WheelDown].load(std::memory_order_relaxed);
            return notch != 0 && Clock::now().time_since_epoch().count() - notch < std::chrono::duration_cast<Clock::duration>(Tap).count();
        }
        if (key >= keys::LeftButton && key <= keys::ForwardButton)
        {
            const std::uint32_t bit = 1u << (key - keys::LeftButton);
            return (m_Input.mouseButtons() & bit) != 0 && (m_Device.suppressedButtons() & bit) == 0;
        }
        switch (key)
        {
        case keys::Shift:
            return m_Input.keyHeld(keys::LeftShift) || m_Input.keyHeld(keys::RightShift);
        case keys::Control:
            return m_Input.keyHeld(keys::LeftControl) || m_Input.keyHeld(keys::RightControl);
        case keys::Alt:
            return m_Input.keyHeld(keys::LeftAlt) || m_Input.keyHeld(keys::RightAlt);
        default:
            return key != 0 && key < keys::MouseKeys && m_Input.keyHeld(static_cast<brunner::KeyPosition>(key));
        }
    }

    KeyCode DesktopKeys::pressed() const noexcept
    {
        for (const KeyName& key : Names)
        {
            if (held(key.Key))
            {
                return key.Key;
            }
        }
        return 0;
    }

    void DesktopKeys::turnWheel(std::int32_t notch) noexcept
    {
        if (notch != 0)
        {
            m_Notches[notch < 0].store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
        }
    }
}
