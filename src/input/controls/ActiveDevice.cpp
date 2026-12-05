#include <blackout/input/controls/ActiveDevice.hpp>

#include <algorithm>

namespace blackout::input
{
    bool ActiveDevice::observe(const brunner::ControllerPad& pad, bool connected, bool aimPressed) noexcept
    {
        if (!connected)
        {
            return false;
        }
        constexpr auto pushed = [](std::int32_t value)
        {
            return value < -16000 || value > 16000;
        };
        const bool pressed = std::ranges::any_of(pad.Analog, [](std::uint8_t pressure)
        {
            return pressure > 0x20;
        });
        if (pad.Buttons != 0 || pushed(pad.LeftX) || pushed(pad.LeftY) || pushed(pad.RightX) || pushed(pad.RightY) || pressed || aimPressed)
        {
            return select(false);
        }
        return false;
    }

    bool ActiveDevice::gamepad(const brunner::ControllerEvent& event)
    {
        using Kind = brunner::ControllerEvent::Kind;
        switch (event.Type)
        {
        case Kind::ButtonDown:
        case Kind::Axis:
            m_Gamepad.store(event.Device, std::memory_order_relaxed);
            break;
        case Kind::Touch:
        case Kind::ReleaseTouch: {
            if (event.Value < -1 || event.Value > 62)
            {
                break;
            }
            const std::uint64_t bit = std::uint64_t(1) << (event.Value + 1);
            std::scoped_lock lock(m_PointerMutex);
            if (event.Type == Kind::Touch)
            {
                m_Contacts[event.Device] |= bit;
            }
            else if (const auto contact = m_Contacts.find(event.Device); contact != m_Contacts.end() && (contact->second &= ~bit) == 0)
            {
                m_Contacts.erase(contact);
            }
            m_Gamepad.store(event.Device, std::memory_order_relaxed);
            return select(false);
        }
        case Kind::Removed: {
            std::scoped_lock lock(m_PointerMutex);
            m_Contacts.erase(event.Device);
            if (m_Contacts.empty())
            {
                m_MouseButtons.store(0, std::memory_order_relaxed);
            }
            std::uint32_t device = event.Device;
            m_Gamepad.compare_exchange_strong(device, 0, std::memory_order_relaxed);
        }
        break;
        default:
            break;
        }
        return false;
    }

    bool ActiveDevice::pointer(const PointerPacket& packet)
    {
        std::scoped_lock lock(m_PointerMutex);
        const std::uint32_t suppressed = m_MouseButtons.load(std::memory_order_relaxed);
        const bool touchpad = !m_Contacts.empty();
        // A release can follow the last finger's lifting, and still be the touchpad's.
        const std::uint32_t released = packet.Up & ~suppressed;
        m_MouseButtons.store((suppressed & ~(packet.Down | packet.Up)) | (touchpad ? packet.Down : 0), std::memory_order_relaxed);
        if (touchpad)
        {
            select(false);
            return false;
        }
        return packet.MotionOrWheel || packet.Down != 0 || released != 0;
    }
}
