#include "ControllerPorts.hpp"
#include <blackout/ServiceRef.hpp>
#include <cstdio>

namespace input
{
    ControllerPorts ControllerPorts::s_Instance;

    void ControllerPorts::prepareTriggers(int port, bool connected, std::uint8_t& left, std::uint8_t& right)
    {
        if (static_cast<unsigned>(port) >= m_Rested.size())
            return;
        auto& rested = m_Rested[port];
        if (!connected)
        {
            rested.store(0, std::memory_order_relaxed);
            return;
        }

        // A newly connected pad can report pressure before either trigger has been touched.
        auto armed = rested.load(std::memory_order_relaxed);
        if (armed == 3)
            return;
        constexpr std::uint8_t release = 0x20;
        const std::uint8_t released = (left <= release ? 1 : 0) | (right <= release ? 2 : 0);
        if ((released & ~armed) != 0)
            armed = rested.fetch_or(released, std::memory_order_relaxed) | released;
        if (armed == 3)
            return;
        if (!(armed & 1))
            left = 0;
        if (!(armed & 2))
            right = 0;
        if (!m_Reported.exchange(true, std::memory_order_relaxed))
        {
            char message[96];
            std::snprintf(message, sizeof(message), "Controller %d trigger pressed before a release, ignored", port + 1);
            m_API->log(message);
        }
    }

    bool ControllerPorts::publish(const blackout::ModAPI& api, const blackout::ControllerInput& response)
    {
        blackout::ServiceRef<blackout::PointerInput> pointer(api, blackout::PointerInputService);
        if (!pointer)
            return false;
        auto& self = s_Instance;
        for (auto& port : self.m_Rested) port.store(0, std::memory_order_relaxed);
        self.m_Reported.store(false, std::memory_order_relaxed);
        self.m_API = &api;
        self.m_Pointer = &*pointer;
        self.m_Service = { response, [](int port, bool connected, std::uint8_t& left, std::uint8_t& right)
        {
            s_Instance.prepareTriggers(port, connected, left, right);
        }, [](int port, std::uint16_t& left, std::uint16_t& right)
        {
            if (port == 0 && s_Instance.m_Pointer->keyboardActive())
                left = right = 0;
            else
                s_Instance.m_Service.Response.rumble(left, right);
        } };
        return api.publishService(blackout::ControllerPortsService, &self.m_Service);
    }
}
