#pragma once
#include <atomic>
#include <blackout/InputActivity.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PortMapping.hpp>
#include <map>
#include <mutex>

namespace input
{
    class ActiveDevice
    {
    public:
        static bool publish(const blackout::ModAPI& api);

        static bool observe(const blackout::PadReport& sample);
        static bool desktop();
        static const blackout::InputActivity& service();

    private:
        static ActiveDevice s_Instance;
        std::atomic<bool> m_Keyboard{ true };
        std::atomic<std::uint32_t> m_Gamepad{};
        std::atomic<std::uint8_t> m_MouseButtons{};
        std::mutex m_PointerMutex;
        std::map<std::uint32_t, std::uint64_t> m_Contacts;

        bool select(bool keyboard);

        bool gamepad(std::uint32_t device, blackout::GamepadSignal signal, int value);
        blackout::PointerRoute pointer(blackout::PointerPacket packet);
    };
}
