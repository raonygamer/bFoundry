#pragma once
#include <blackout/InputPolling.hpp>

namespace blackout
{
    // Physical Xbox button order. Switches report zero or 32767 and triggers retain their native precision.
    using GamepadPressures = std::array<std::int16_t, 16>;

    struct GamepadTransport
    {
        PortButtons (*ReadPort)(int port);
        GamepadPressures (*ReadActive)();
        bool (*HasTouchpad)(unsigned vendor, unsigned product);
    };

    inline constexpr char GamepadTransportService[] = "input.gamepad.transport.1";
}
