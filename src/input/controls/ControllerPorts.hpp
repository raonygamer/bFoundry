#pragma once
#include <array>
#include <atomic>
#include <blackout/ControllerInput.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/PortMapping.hpp>

namespace input
{
    class ControllerPorts
    {
    public:
        static bool publish(const blackout::ModAPI& api, const blackout::ControllerInput& response);

    private:
        static ControllerPorts s_Instance;
        std::array<std::atomic<std::uint8_t>, 4> m_Rested{};
        std::atomic<bool> m_Reported{};
        const blackout::ModAPI* m_API{};
        const blackout::PointerInput* m_Pointer{};
        blackout::ControllerPorts m_Service{};
        bool map(const blackout::PortContext& context, blackout::PadReport& report, blackout::GamepadButtons* physical);
        void prepareTriggers(int port, bool connected, std::uint8_t& left, std::uint8_t& right);
    };
}
