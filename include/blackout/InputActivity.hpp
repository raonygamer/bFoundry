#pragma once
#include <cstdint>

namespace blackout
{
    enum class GamepadSignal : std::uint8_t
    {
        ButtonDown,
        Axis,
        Touch,
        ReleaseTouch,
        Removed
    };

    enum class PointerOrigin : std::uint8_t
    {
        Unknown,
        Mouse,
        Gamepad
    };

    struct PointerPacket
    {
        PointerOrigin Origin;
        // Bits 0..4 represent the primary, secondary, middle and two side buttons.
        std::uint8_t Down, Up;
        bool MotionOrWheel;
    };

    struct PointerRoute
    {
        bool Forward, DeviceChanged;
    };

    struct InputActivity
    {
        bool (*Desktop)();
        bool (*Gamepad)(std::uint32_t device, GamepadSignal, int value);
        PointerRoute (*Pointer)(PointerPacket);
        bool (*KeyboardActive)();
        std::uint32_t (*SelectedGamepad)();
        std::uint8_t (*SuppressedButtons)();

        bool desktop() const
        {
            return Desktop();
        }

        bool gamepad(std::uint32_t device, GamepadSignal signal, int value = 0) const
        {
            return Gamepad(device, signal, value);
        }

        PointerRoute pointer(PointerPacket packet) const
        {
            return Pointer(packet);
        }

        bool keyboardActive() const
        {
            return KeyboardActive();
        }

        std::uint32_t selectedGamepad() const
        {
            return SelectedGamepad();
        }

        std::uint8_t suppressedButtons() const
        {
            return SuppressedButtons();
        }
    };

    inline constexpr char InputActivityService[] = "input.activity.1";
}
