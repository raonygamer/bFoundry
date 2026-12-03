#pragma once
#include <blackout/GamepadEffects.hpp>
#include <blackout/InputPolling.hpp>

namespace blackout
{
    // Physical Xbox button order. Switches report zero or 32767 and triggers retain their native precision.
    using GamepadPressures = std::array<std::int16_t, 16>;

    // What the host can tell about a connected gamepad model.
    struct GamepadModel
    {
        GamepadFamily Family{};
        std::uint32_t Touchpads{};
    };

    struct GamepadTransport
    {
        PortButtons (*ReadPort)(int port);
        GamepadPressures (*ReadActive)();
        bool (*Describe)(unsigned vendor, unsigned product, GamepadModel& model);

        PortButtons readPort(int port) const
        {
            return ReadPort(port);
        }

        GamepadPressures readActive() const
        {
            return ReadActive();
        }

        bool describe(unsigned vendor, unsigned product, GamepadModel& model) const
        {
            return Describe(vendor, product, model);
        }
    };

    inline constexpr char GamepadTransportService[] = "input.gamepad.transport.2";
}
