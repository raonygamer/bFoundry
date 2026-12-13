#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace runner
{
    class Input;
}

namespace foundry::input
{
    class ActiveDevice;

    // A key a binding names: a keyboard key's USB HID usage, below MouseKeys, then the
    // mouse's buttons and wheel, then the modifiers on either side.
    using KeyCode = std::uint32_t;

    namespace keys
    {
        constexpr KeyCode A = 0x04;
        constexpr KeyCode D = 0x07;
        constexpr KeyCode S = 0x16;
        constexpr KeyCode W = 0x1A;
        constexpr KeyCode Enter = 0x28;
        constexpr KeyCode Escape = 0x29;
        constexpr KeyCode Backspace = 0x2A;
        constexpr KeyCode Space = 0x2C;
        constexpr KeyCode F7 = 0x40;
        constexpr KeyCode F8 = 0x41;
        constexpr KeyCode F9 = 0x42;
        constexpr KeyCode Delete = 0x4C;
        constexpr KeyCode Right = 0x4F;
        constexpr KeyCode Left = 0x50;
        constexpr KeyCode Down = 0x51;
        constexpr KeyCode Up = 0x52;
        constexpr KeyCode LeftControl = 0xE0;
        constexpr KeyCode LeftShift = 0xE1;
        constexpr KeyCode LeftAlt = 0xE2;
        constexpr KeyCode RightControl = 0xE4;
        constexpr KeyCode RightShift = 0xE5;
        constexpr KeyCode RightAlt = 0xE6;

        // The mouse's buttons, in runner::MouseButton's order, from here.
        constexpr KeyCode MouseKeys = 0x200;
        constexpr KeyCode LeftButton = MouseKeys;
        constexpr KeyCode MiddleButton = MouseKeys + 1;
        constexpr KeyCode RightButton = MouseKeys + 2;
        constexpr KeyCode BackButton = MouseKeys + 3;
        constexpr KeyCode ForwardButton = MouseKeys + 4;
        // A notch of the wheel holds what is bound to it for a tap.
        constexpr KeyCode WheelUp = MouseKeys + 0x10;
        constexpr KeyCode WheelDown = MouseKeys + 0x11;
        // Either side's.
        constexpr KeyCode Shift = MouseKeys + 0x20;
        constexpr KeyCode Control = MouseKeys + 0x21;
        constexpr KeyCode Alt = MouseKeys + 0x22;
    }

    // The keyboard's keys and the mouse's buttons and wheel, by the names bindings give
    // them, held as bRunner reads them. Keys are bound by where they sit, named as on a US
    // keyboard, and labelled as the user's layout prints them. Thread-safe.
    class FOUNDRY_API DesktopKeys
    {
    public:
        DesktopKeys(runner::Input& hostInput, const ActiveDevice& activeDevice) noexcept;

        // The key named name, case ignored, or 0.
        static KeyCode Code(std::string_view name) noexcept;
        // The key's name, as bindings write it, or empty for none.
        static std::string_view Name(KeyCode key) noexcept;
        static bool IsMouse(KeyCode key) noexcept;

        static bool IsWheel(KeyCode key) noexcept
        {
            return key == keys::WheelUp || key == keys::WheelDown;
        }

        // The key as the user's keyboard labels it: what it types there where that differs
        // from a US keyboard's, otherwise its name.
        std::string Label(KeyCode key) const;

        // Whether the key is held. A notch of the wheel holds its key for a tap; the mouse's
        // buttons a touchpad pressed are not held.
        bool Held(KeyCode key) const noexcept;

        // The first named key held, or 0.
        KeyCode GetPressed() const noexcept;

        // The wheel turned notch notches, away from the user positive.
        void TurnWheel(std::int32_t notch) noexcept;

    private:
        using Clock = std::chrono::steady_clock;

        runner::Input& input;
        const ActiveDevice& device;
        // When the wheel last turned up and down.
        std::array<std::atomic<Clock::rep>, 2> notches = {};
    };
}
