#pragma once
#include <blackout/GamepadEffects.hpp>
#include <blackout/InputPolling.hpp>

namespace blackout
{
    struct PadReport
    {
        GamepadButtons Buttons;
        std::int16_t LX, LY, RX, RY;
    };

    struct PortContext
    {
        int Port;
        GamepadDevice Device;
        bool Menu, RelativePointer, TextEntry, DesktopAvailable, Captured;
    };

    struct PortMapping
    {
        // physical is optional. It receives the sample after connection settling and before remapping.
        bool (*Map)(const PortContext&, PadReport&, GamepadButtons* physical);
        void (*Rumble)(int port, std::uint16_t& left, std::uint16_t& right);

        bool map(const PortContext& context, PadReport& report, GamepadButtons* physical) const
        {
            return Map(context, report, physical);
        }

        void rumble(int port, std::uint16_t& left, std::uint16_t& right) const
        {
            Rumble(port, left, right);
        }
    };

    inline constexpr char PortMappingService[] = "input.ports.mapping.1";
}
