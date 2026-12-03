#pragma once
#include <blackout/GamepadSource.hpp>
#include <blackout/GamepadTransport.hpp>
#include <blackout/ModAPI.hpp>

namespace input
{
    class GamepadSource
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static const blackout::GamepadTransport* s_Transport;
        static int pressed();
        static bool hasTouchpad(unsigned vendor, unsigned product);
    };
}
