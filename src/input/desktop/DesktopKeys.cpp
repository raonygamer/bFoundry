#include "DesktopKeys.hpp"
#include "DesktopWindow.hpp"
#include "input/controls/ActiveDevice.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <numeric>
#include <string>

namespace input
{
    namespace
    {
        constexpr uint64_t s_TapMS = 80;
        // The wheel binds as two keys, codes Windows leaves unassigned. A notch holds what is bound to it for one tap.
        constexpr int s_WheelUp = 0x0E;
        constexpr int s_WheelDown = 0x0F;
        std::atomic<uint64_t> s_WheelMS[2] = {}; // the last notch up, down

        uint64_t nowMS()
        {
            auto since = std::chrono::steady_clock::now().time_since_epoch();
            return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(since).count()) + 1;
        }

        struct Name
        {
            int VK;
            const char* Label;
        };

        constexpr Name s_Names[] = {
            { VK_LBUTTON, "LMB" },
            { VK_RBUTTON, "RMB" },
            { VK_MBUTTON, "MMB" },
            { VK_XBUTTON1, "Mouse4" },
            { VK_XBUTTON2, "Mouse5" },
            { s_WheelUp, "Wheel Up" },
            { s_WheelDown, "Wheel Down" },
            { VK_SPACE, "Space" },
            { VK_RETURN, "Enter" },
            { VK_ESCAPE, "Escape" },
            { VK_BACK, "Backspace" },
            { VK_TAB, "Tab" },
            { VK_SHIFT, "Shift" },
            { VK_CONTROL, "Ctrl" },
            { VK_MENU, "Alt" },
            { VK_CAPITAL, "CapsLock" },
            { VK_UP, "Up" },
            { VK_DOWN, "Down" },
            { VK_LEFT, "Left" },
            { VK_RIGHT, "Right" },
            { VK_INSERT, "Insert" },
            { VK_DELETE, "Delete" },
            { VK_HOME, "Home" },
            { VK_END, "End" },
            { VK_PRIOR, "PageUp" },
            { VK_NEXT, "PageDown" },
            { 'A', "A" },
            { 'B', "B" },
            { 'C', "C" },
            { 'D', "D" },
            { 'E', "E" },
            { 'F', "F" },
            { 'G', "G" },
            { 'H', "H" },
            { 'I', "I" },
            { 'J', "J" },
            { 'K', "K" },
            { 'L', "L" },
            { 'M', "M" },
            { 'N', "N" },
            { 'O', "O" },
            { 'P', "P" },
            { 'Q', "Q" },
            { 'R', "R" },
            { 'S', "S" },
            { 'T', "T" },
            { 'U', "U" },
            { 'V', "V" },
            { 'W', "W" },
            { 'X', "X" },
            { 'Y', "Y" },
            { 'Z', "Z" },
            { '0', "0" },
            { '1', "1" },
            { '2', "2" },
            { '3', "3" },
            { '4', "4" },
            { '5', "5" },
            { '6', "6" },
            { '7', "7" },
            { '8', "8" },
            { '9', "9" },
            { VK_F1, "F1" },
            { VK_F2, "F2" },
            { VK_F3, "F3" },
            { VK_F4, "F4" },
            { VK_F5, "F5" },
            { VK_F6, "F6" },
            { VK_F7, "F7" },
            { VK_F8, "F8" },
            { VK_F9, "F9" },
            { VK_F10, "F10" },
            { VK_F11, "F11" },
            { VK_F12, "F12" },
            { VK_NUMPAD0, "Numpad0" },
            { VK_NUMPAD1, "Numpad1" },
            { VK_NUMPAD2, "Numpad2" },
            { VK_NUMPAD3, "Numpad3" },
            { VK_NUMPAD4, "Numpad4" },
            { VK_NUMPAD5, "Numpad5" },
            { VK_NUMPAD6, "Numpad6" },
            { VK_NUMPAD7, "Numpad7" },
            { VK_NUMPAD8, "Numpad8" },
            { VK_NUMPAD9, "Numpad9" },
            { VK_ADD, "NumpadPlus" },
            { VK_SUBTRACT, "NumpadMinus" },
            { VK_MULTIPLY, "NumpadStar" },
            { VK_DIVIDE, "NumpadSlash" },
            { VK_DECIMAL, "NumpadPeriod" },
            { VK_OEM_3, "Backtick" },
            { VK_OEM_MINUS, "Minus" },
            { VK_OEM_PLUS, "Equals" },
            { VK_OEM_4, "LBracket" },
            { VK_OEM_6, "RBracket" },
            { VK_OEM_5, "Backslash" },
            { VK_OEM_1, "Semicolon" },
            { VK_OEM_7, "Quote" },
            { VK_OEM_COMMA, "Comma" },
            { VK_OEM_PERIOD, "Period" },
            { VK_OEM_2, "Slash" },
        };

        // US layout scan codes of the keys that move with the layout: a bind names the US key at that position
        struct Position
        {
            int VK;
            UINT Scan;
        };

        constexpr Position s_Positions[] = {
            { '1', 0x02 },
            { '2', 0x03 },
            { '3', 0x04 },
            { '4', 0x05 },
            { '5', 0x06 },
            { '6', 0x07 },
            { '7', 0x08 },
            { '8', 0x09 },
            { '9', 0x0A },
            { '0', 0x0B },
            { VK_OEM_MINUS, 0x0C },
            { VK_OEM_PLUS, 0x0D },
            { 'Q', 0x10 },
            { 'W', 0x11 },
            { 'E', 0x12 },
            { 'R', 0x13 },
            { 'T', 0x14 },
            { 'Y', 0x15 },
            { 'U', 0x16 },
            { 'I', 0x17 },
            { 'O', 0x18 },
            { 'P', 0x19 },
            { VK_OEM_4, 0x1A },
            { VK_OEM_6, 0x1B },
            { 'A', 0x1E },
            { 'S', 0x1F },
            { 'D', 0x20 },
            { 'F', 0x21 },
            { 'G', 0x22 },
            { 'H', 0x23 },
            { 'J', 0x24 },
            { 'K', 0x25 },
            { 'L', 0x26 },
            { VK_OEM_1, 0x27 },
            { VK_OEM_7, 0x28 },
            { VK_OEM_3, 0x29 },
            { VK_OEM_5, 0x2B },
            { 'Z', 0x2C },
            { 'X', 0x2D },
            { 'C', 0x2E },
            { 'V', 0x2F },
            { 'B', 0x30 },
            { 'N', 0x31 },
            { 'M', 0x32 },
            { VK_OEM_COMMA, 0x33 },
            { VK_OEM_PERIOD, 0x34 },
            { VK_OEM_2, 0x35 },
        };

        int code(const char* label)
        {
            if (label)
                for (const Name& key : s_Names)
                    if (_stricmp(key.Label, label) == 0)
                        return key.VK;
            return 0;
        }

        const char* nameOf(int vk)
        {
            for (const Name& n : s_Names)
                if (n.VK == vk)
                    return n.Label;
            return nullptr;
        }

        UINT scanOf(int vk)
        {
            for (const Position& p : s_Positions)
                if (p.VK == vk)
                    return p.Scan;
            return 0;
        }

        std::atomic<HKL> s_Layout{};

        int liveVK(int vk)
        {
            struct Translation
            {
                HKL Layout{};
                std::array<int, 256> Keys{};
            };

            thread_local Translation s_Translation;
            const auto layout = s_Layout.load(std::memory_order_relaxed);
            if (!layout || static_cast<unsigned>(vk) >= s_Translation.Keys.size())
                return vk;
            if (s_Translation.Layout != layout)
            {
                std::iota(s_Translation.Keys.begin(), s_Translation.Keys.end(), 0);
                for (const auto& position : s_Positions)
                {
                    const auto key = MapVirtualKeyExW(position.Scan, MAPVK_VSC_TO_VK_EX, layout);
                    if (key)
                        s_Translation.Keys[position.VK] = static_cast<int>(key);
                }
                s_Translation.Layout = layout;
            }
            return s_Translation.Keys[vk];
        }

        // a key the window was sent, as the position bound to it
        int bindingPosition(int live)
        {
            if (nameOf(live) && !scanOf(live))
                return live;
            UINT scan = MapVirtualKeyExW(UINT(live), MAPVK_VK_TO_VSC, s_Layout.load(std::memory_order_relaxed));
            for (const Position& p : s_Positions)
                if (p.Scan == scan)
                    return p.VK;
            return live;
        }

        // the key as the player's keyboard labels it
        std::string label(int vk)
        {
            int live = liveVK(vk);
            if (live == vk)
                return nameOf(vk);
            bool alnum = (live >= 'A' && live <= 'Z') || (live >= '0' && live <= '9');
            if (alnum)
                return std::string(1, char(live));
            // the top bit flags a dead key
            UINT c = MapVirtualKeyExW(UINT(live), MAPVK_VK_TO_CHAR, s_Layout.load(std::memory_order_relaxed)) & 0x7FFF;
            // a comma would split the key list
            if (c == ',')
                return nameOf(VK_OEM_COMMA);
            if (c > ' ' && c < 0x7F)
                return std::string(1, char(c));
            return nameOf(vk);
        }

        bool isWheel(int vk)
        {
            return vk == s_WheelUp || vk == s_WheelDown;
        }

        bool keyDown(int vk)
        {
            if (isWheel(vk))
                return nowMS() - s_WheelMS[vk == s_WheelDown] < s_TapMS;
            // Win32 virtual keys interleave VK_CANCEL with the five raw mouse buttons.
            static constexpr std::uint8_t s_MouseButtonMasks[]{ 0, 1, 2, 0, 4, 8, 16 };
            if (vk >= VK_LBUTTON && vk <= VK_XBUTTON2 && s_MouseButtonMasks[vk])
                if (ActiveDevice::service().suppressedButtons() & s_MouseButtonMasks[vk])
                    return false;
            return GetAsyncKeyState(liveVK(vk)) < 0;
        }

        bool mouse(int vk)
        {
            bool button = vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
            return button || isWheel(vk);
        }

        int pressedKey()
        {
            for (const Name& n : s_Names)
                if (keyDown(n.VK))
                    return n.VK;
            return 0;
        }

    }

    void DesktopKeys::setLayout(HKL layout)
    {
        s_Layout.store(layout, std::memory_order_relaxed);
    }

    int DesktopKeys::position(int virtualKey)
    {
        return bindingPosition(virtualKey);
    }

    bool DesktopKeys::held(int key)
    {
        return keyDown(key);
    }

    void DesktopKeys::wheel(int notch)
    {
        s_WheelMS[notch < 0] = nowMS();
    }

    const blackout::KeyboardHardware& DesktopKeys::service()
    {
        static constexpr blackout::KeyboardHardware s_Hardware{ code, nameOf, [](int key) -> const char*
        {
            thread_local std::string s_Label;
            s_Label = nameOf(key) ? label(key) : "";
            return s_Label.c_str();
        }, keyDown, mouse, isWheel, pressedKey };
        return s_Hardware;
    }

}
