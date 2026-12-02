#pragma once
#include <cstdint>

namespace blackout
{
    // Input filters operate on the retail stick samples and motor amplitudes.
    struct ControllerInput
    {
        void (*Axes)(std::int16_t& lx, std::int16_t& ly, std::int16_t& rx, std::int16_t& ry);
        void (*Look)(float& x, float& y, bool aiming);
        void (*Rumble)(std::uint16_t& left, std::uint16_t& right);
        bool (*HoldAim)();
        bool (*AimAssist)();

        void axes(std::int16_t& lx, std::int16_t& ly, std::int16_t& rx, std::int16_t& ry) const
        {
            Axes(lx, ly, rx, ry);
        }

        void look(float& x, float& y, bool aiming) const
        {
            Look(x, y, aiming);
        }

        void rumble(std::uint16_t& left, std::uint16_t& right) const
        {
            Rumble(left, right);
        }

        bool holdAim() const
        {
            return HoldAim();
        }

        bool aimAssist() const
        {
            return AimAssist();
        }
    };

    struct ControllerPorts
    {
        ControllerInput Response;
        void (*PrepareTriggers)(int port, bool connected, std::uint8_t& left, std::uint8_t& right);
        void (*Rumble)(int port, std::uint16_t& left, std::uint16_t& right);

        void prepareTriggers(int port, bool connected, std::uint8_t& left, std::uint8_t& right) const
        {
            PrepareTriggers(port, connected, left, right);
        }

        void rumble(int port, std::uint16_t& left, std::uint16_t& right) const
        {
            Rumble(port, left, right);
        }
    };

    inline constexpr char ControllerPortsService[] = "input.controller.ports.1";
    inline constexpr char ControllerInputService[] = "input.controller.response.1";
}
