#pragma once
#include <blackout/PortMapping.hpp>

namespace blackout
{
    struct GamepadSource
    {
        PortButtons (*Read)(int port);
        int (*Pressed)();
        bool (*HasTouchpad)(unsigned vendor, unsigned product);

        PortButtons read(int port) const
        {
            return Read(port);
        }

        int pressed() const
        {
            return Pressed();
        }

        bool hasTouchpad(unsigned vendor, unsigned product) const
        {
            return HasTouchpad(vendor, product);
        }
    };

    inline constexpr char GamepadSourceService[] = "input.gamepad.source.1";

    struct PortReports
    {
        void (*Map)(int port, GamepadDevice device, PadReport& report, GamepadButtons* physical);

        void map(int port, GamepadDevice device, PadReport& report, GamepadButtons* physical) const
        {
            Map(port, device, report, physical);
        }
    };

    inline constexpr char PortReportsService[] = "input.ports.reports.1";
}
