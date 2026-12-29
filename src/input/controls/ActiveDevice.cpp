#include <foundry/input/controls/ActiveDevice.hpp>

#include <algorithm>
#include <cstddef>

namespace foundry::input
{
    bool ActiveDevice::Observe(const foundry::host::ControllerPad& pad, const foundry::host::ControllerPad& previous) noexcept
    {
        if ((pad.Buttons & ~previous.Buttons) != 0)
        {
            return Select(false);
        }
        for (std::size_t i = 0; i < pad.Analog.size(); ++i)
        {
            if (pad.Analog[i] > 0x20 && previous.Analog[i] <= 0x20)
            {
                return Select(false);
            }
        }
        for (const auto axis : { &foundry::host::ControllerPad::LeftX, &foundry::host::ControllerPad::LeftY, &foundry::host::ControllerPad::RightX, &foundry::host::ControllerPad::RightY })
        {
            constexpr int Threshold = 16000;
            if ((pad.*axis > Threshold && previous.*axis <= Threshold) || (pad.*axis < -Threshold && previous.*axis >= -Threshold))
            {
                return Select(false);
            }
        }
        return false;
    }

    bool ActiveDevice::Gamepad(const foundry::host::ControllerEvent& event)
    {
        using Kind = foundry::host::ControllerEvent::Kind;
        switch (event.Type)
        {
        case Kind::ButtonDown:
        case Kind::Axis:
            gamepad.store(event.Device, std::memory_order_relaxed);
            break;
        case Kind::ExtraButton: {
            std::scoped_lock lock(pointerMutex);
            contacts[event.Device].Pad.Receive(event, std::chrono::steady_clock::now());
            if (event.Down)
            {
                gamepad.store(event.Device, std::memory_order_relaxed);
                return Select(false);
            }
            break;
        }
        case Kind::Touch:
        case Kind::ReleaseTouch: {
            if (event.Value < -1 || event.Value > 62)
            {
                break;
            }
            const std::uint64_t bit = std::uint64_t(1) << (event.Value + 1);
            std::scoped_lock lock(pointerMutex);
            auto& surface = contacts[event.Device];
            if (event.Type == Kind::Touch)
                surface.Contacts |= bit;
            else
                surface.Contacts &= ~bit;
            surface.Pad.Receive(event, std::chrono::steady_clock::now());
            gamepad.store(event.Device, std::memory_order_relaxed);
            return Select(false);
        }
        case Kind::Removed: {
            std::scoped_lock lock(pointerMutex);
            contacts.erase(event.Device);
            if (std::ranges::none_of(contacts, [](const auto& entry)
            {
                return entry.second.Contacts != 0;
            }))
            {
                mouseButtons.store(0, std::memory_order_relaxed);
            }
            std::uint32_t device = event.Device;
            gamepad.compare_exchange_strong(device, 0, std::memory_order_relaxed);
        }
        break;
        default:
            break;
        }
        return false;
    }

    ButtonMask ActiveDevice::Extra(std::uint32_t device, bool doubleTap, bool focused)
    {
        if (!device)
            return 0;
        std::scoped_lock lock(pointerMutex);
        const auto it = contacts.find(device);
        if (it == contacts.end())
            return 0;
        if (!focused)
        {
            it->second.Pad = {};
            it->second.Contacts = 0;
            return 0;
        }
        return it->second.Pad.Sample(std::chrono::steady_clock::now(), doubleTap);
    }

    bool ActiveDevice::Pointer(const PointerPacket& packet)
    {
        std::scoped_lock lock(pointerMutex);
        const std::uint32_t suppressed = mouseButtons.load(std::memory_order_relaxed);
        const bool touchpad = std::ranges::any_of(contacts, [](const auto& entry)
        {
            return entry.second.Contacts != 0;
        });
        // A release can follow the last finger's lifting, and still be the touchpad's.
        const std::uint32_t released = packet.Up & ~suppressed;
        mouseButtons.store((suppressed & ~(packet.Down | packet.Up)) | (touchpad ? packet.Down : 0), std::memory_order_relaxed);
        if (touchpad)
        {
            Select(false);
            return false;
        }
        return packet.MotionOrWheel || packet.Down != 0 || released != 0;
    }
}
