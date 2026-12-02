#include "ActiveDevice.hpp"
#include "../desktop/DesktopWindow.hpp"
#include "../dualsense/AdaptiveTriggers.hpp"
#include <algorithm>

namespace input
{
    ActiveDevice ActiveDevice::s_Instance;

    bool ActiveDevice::select(bool keyboard)
    {
        return m_Keyboard.load(std::memory_order_relaxed) != keyboard && m_Keyboard.exchange(keyboard, std::memory_order_relaxed) != keyboard;
    }

    bool ActiveDevice::desktop()
    {
        return s_Instance.select(true);
    }

    bool ActiveDevice::observe(const blackout::PadReport& sample)
    {
        if (!sample.Buttons.Connected)
            return false;
        constexpr auto pushed = [](int value)
        {
            return value < -16000 || value > 16000;
        };
        if (sample.Buttons.Digital || pushed(sample.LX) || pushed(sample.LY) || pushed(sample.RX) || pushed(sample.RY) ||
            std::ranges::any_of(sample.Buttons.Analog, [](auto pressure)
        {
            return pressure > 0x20;
        }) ||
            AdaptiveTriggers::aim().Pressed)
            return s_Instance.select(false);
        return false;
    }

    bool ActiveDevice::gamepad(std::uint32_t device, blackout::GamepadSignal signal, int value)
    {
        using enum blackout::GamepadSignal;
        switch (signal)
        {
        case Axis:
            if (value >= -16384 && value <= 16384)
                break;
            [[fallthrough]];
        case ButtonDown:
            m_Gamepad.store(device, std::memory_order_relaxed);
            break;
        case Touch:
        case ReleaseTouch: {
            if (value < -1 || value > 62)
                break;
            const auto bit = std::uint64_t{ 1 } << (value + 1);
            std::lock_guard lock(m_PointerMutex);
            if (signal == Touch)
                m_Contacts[device] |= bit;
            else if (auto it = m_Contacts.find(device); it != m_Contacts.end() && !(it->second &= ~bit))
                m_Contacts.erase(it);
            m_Gamepad.store(device, std::memory_order_relaxed);
            return select(false);
        }
        case Removed: {
            std::lock_guard lock(m_PointerMutex);
            m_Contacts.erase(device);
            if (m_Contacts.empty())
                m_MouseButtons.store(0, std::memory_order_relaxed);
            m_Gamepad.compare_exchange_strong(device, 0, std::memory_order_relaxed);
            break;
        }
        }
        return false;
    }

    blackout::PointerRoute ActiveDevice::pointer(blackout::PointerPacket packet)
    {
        using enum blackout::PointerOrigin;
        std::lock_guard lock(m_PointerMutex);
        const auto suppressed = m_MouseButtons.load(std::memory_order_relaxed);
        const bool gamepad = packet.Origin == Gamepad || (packet.Origin == Unknown && !m_Contacts.empty());
        const auto released = packet.Origin == Unknown ? packet.Up & ~suppressed : packet.Up;
        // A synthesized mouse-up can arrive after SDL has reported the last finger lifting.
        m_MouseButtons.store((suppressed & ~(packet.Down | packet.Up)) | (gamepad ? packet.Down : 0), std::memory_order_relaxed);
        if (gamepad)
            return { false, select(false) };
        return { packet.MotionOrWheel || packet.Down != 0 || released != 0, false };
    }

    bool ActiveDevice::publish(const blackout::ModAPI& api)
    {
        auto& self = s_Instance;
        {
            std::lock_guard lock(self.m_PointerMutex);
            self.m_Contacts.clear();
            self.m_MouseButtons.store(0);
            self.m_Gamepad.store(0);
            self.m_Keyboard.store(true);
        }
        return api.publishService(blackout::InputActivityService, &service());
    }

    const blackout::InputActivity& ActiveDevice::service()
    {
        static constexpr blackout::InputActivity s_Service{ desktop, [](std::uint32_t device, blackout::GamepadSignal signal, int value)
        {
            const bool changed = s_Instance.gamepad(device, signal, value);
            if (changed)
                DesktopWindow::refresh();
            return changed;
        }, [](blackout::PointerPacket packet)
        {
            return s_Instance.pointer(packet);
        }, []
        {
            return s_Instance.m_Keyboard.load(std::memory_order_relaxed);
        }, []
        {
            return s_Instance.m_Gamepad.load(std::memory_order_relaxed);
        }, []
        {
            return s_Instance.m_MouseButtons.load(std::memory_order_relaxed);
        } };
        return s_Service;
    }
}
