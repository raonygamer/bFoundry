#include "ControllerPorts.hpp"
#include "ActiveDevice.hpp"
#include "Bindings.hpp"
#include "input/desktop/DesktopWindow.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "input/keyboard/KeyboardPad.hpp"
#include <algorithm>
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

    bool ControllerPorts::map(const blackout::PortContext& context, blackout::PadReport& report, blackout::GamepadButtons* physical)
    {
        auto& buttons = report.Buttons;
        auto& pressure = buttons.Analog;
        prepareTriggers(context.Port, buttons.Connected, pressure[6], pressure[7]);
        if (physical)
            *physical = buttons;
        bool changed = ActiveDevice::observe(report);
        const auto layout = Bindings::layout();
        const bool active = buttons.Digital || std::ranges::any_of(pressure, [](auto value)
        {
            return value != 0;
        });
        AdaptiveTriggers::effects().filter({ context.Port, context.Device, buttons.Connected, active, !context.Menu, layout.Keys }, pressure[6], pressure[7]);
        if (buttons.Connected && !context.Menu)
            Bindings::remap(layout, pressure.data(), buttons.Digital);
        m_Service.Response.axes(report.LX, report.LY, report.RX, report.RY);
        buttons.Connected |= context.Port == 0;
        if (context.Captured)
        {
            const bool connected = buttons.Connected;
            report = {};
            buttons.Connected = connected;
        }
        else if (context.Port == 0)
        {
            const auto& keyboard = KeyboardPad::service();
            if (!context.DesktopAvailable)
                keyboard.suspend();
            else
            {
                const auto keys = keyboard.sample(context.RelativePointer, context.Menu, context.TextEntry);
                for (std::size_t i = 0; i < pressure.size(); ++i)
                    if (keys.Analog[i])
                        pressure[i] = keys.Analog[i];
                buttons.Digital |= keys.Buttons;
                if (keys.LX)
                    report.LX = keys.LX;
                if (keys.LY)
                    report.LY = keys.LY;
                if (keys.RX)
                    report.RX = keys.RX;
                if (keys.RY)
                    report.RY = keys.RY;
                if (keys.Used)
                    changed |= ActiveDevice::desktop();
            }
        }
        return changed;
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
        static constexpr blackout::PortMapping s_Mapping{ [](const blackout::PortContext& context, blackout::PadReport& report, blackout::GamepadButtons* physical)
        {
            return s_Instance.map(context, report, physical);
        }, [](int port, std::uint16_t& left, std::uint16_t& right)
        {
            s_Instance.m_Service.rumble(port, left, right);
        } };
        static constexpr blackout::PortReports s_Reports{ [](int port, blackout::GamepadDevice device, blackout::PadReport& report, blackout::GamepadButtons* physical)
        {
            if (s_Instance.map(DesktopWindow::context(port, device), report, physical))
                DesktopWindow::refresh();
        } };
        return (!DesktopWindow::handle() || api.publishService(blackout::PortReportsService, &s_Reports)) && api.publishService(blackout::ControllerPortsService, &self.m_Service) && api.publishService(blackout::PortMappingService, &s_Mapping);
    }
}
