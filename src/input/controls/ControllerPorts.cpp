#include <foundry/input/controls/ControllerPorts.hpp>

#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/controls/Bindings.hpp>
#include <foundry/input/desktop/DesktopWindow.hpp>
#include <foundry/input/dualsense/AdaptiveTriggers.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>
#include <foundry/input/motion/GyroSettings.hpp>
#include <foundry/input/settings/ControllerSettings.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>

namespace foundry::input
{
    using runner::ControllerPad;

    ControllerPorts::ControllerPorts(runner::Input& input, const Parts& parts) noexcept :
        m_Input(input),
        m_Parts(parts)
    {
    }

    void ControllerPorts::pollEvents()
    {
        std::scoped_lock lock(m_EventMutex);
        std::array<runner::ControllerEvent, 64> events;
        while (const std::size_t count = m_Input.takeControllerEvents(events))
        {
            for (std::size_t i = 0; i < count; i++)
            {
                m_Parts.Device.gamepad(events[i]);
                m_Parts.Gyro.receive(events[i]);
            }
            if (count < events.size())
            {
                break;
            }
        }
        const bool sensors = m_Parts.Gyro.enabled();
        if (sensors != m_Sensors)
        {
            m_Sensors = sensors;
            m_Input.setMotionSensors(sensors);
        }
    }

    runner::ControllerInfo ControllerPorts::activeController() const
    {
        const std::uint32_t selected = m_Parts.Device.selectedGamepad();
        for (std::uint32_t port = 0; selected != 0 && port < PortCount; port++)
        {
            const runner::ControllerInfo info = m_Input.controller(port);
            if (info.Device == selected)
            {
                return info;
            }
        }
        return m_Input.controller(0);
    }

    runner::ControllerPad ControllerPorts::activePad() const
    {
        const runner::ControllerInfo active = activeController();
        std::uint32_t port = 0;
        for (std::uint32_t i = 0; active.Device != 0 && i < PortCount; i++)
        {
            if (m_Input.controller(i).Device == active.Device)
            {
                port = i;
            }
        }
        std::scoped_lock lock(m_PhysicalMutex);
        return m_Physical[port];
    }

    std::int32_t ControllerPorts::pressed() const
    {
        const ControllerPad pad = activePad();
        for (std::int32_t i = 0; i < 16; i++)
        {
            if (held(pad, i))
            {
                return i;
            }
        }
        return -1;
    }

    bool ControllerPorts::held(std::int32_t button) const
    {
        return button >= 0 && button < 16 && held(activePad(), button);
    }

    bool ControllerPorts::held(const runner::ControllerPad& pad, std::int32_t button) noexcept
    {
        // Past a quarter of the analog buttons' travel.
        return button < 8 ? pad.Analog[button] >= 64 : (pad.Buttons >> (button - 8) & 1) != 0;
    }

    void ControllerPorts::prepareTriggers(std::uint32_t port, bool connected, std::uint8_t& left, std::uint8_t& right)
    {
        std::atomic<std::uint8_t>& rested = m_Rested[port];
        if (!connected)
        {
            rested.store(0, std::memory_order_relaxed);
            return;
        }
        std::uint8_t armed = rested.load(std::memory_order_relaxed);
        if (armed == 3)
        {
            return;
        }
        constexpr std::uint8_t Release = 0x20;
        const std::uint8_t released = (left <= Release ? 1 : 0) | (right <= Release ? 2 : 0);
        if ((released & ~armed) != 0)
        {
            armed = rested.fetch_or(released, std::memory_order_relaxed) | released;
        }
        if (armed == 3)
        {
            return;
        }
        if ((armed & 1) == 0)
        {
            left = 0;
        }
        if ((armed & 2) == 0)
        {
            right = 0;
        }
        if (!m_Reported.exchange(true, std::memory_order_relaxed))
        {
            Logger::info("input: port {} trigger held at connect, ignored until released", port + 1);
        }
    }

    bool ControllerPorts::connected(std::uint32_t port, bool controller) noexcept
    {
        if (port < PortCount)
        {
            m_Host[port].store(controller, std::memory_order_relaxed);
        }
        return controller || port == 0;
    }

    void ControllerPorts::filter(std::uint32_t port, ControllerPad& pad) noexcept
    {
        if (port >= PortCount)
        {
            return;
        }
        map(port, pad);
        if (m_Captured.load(std::memory_order_relaxed) != 0)
        {
            pad = {};
        }
    }

    void ControllerPorts::map(std::uint32_t port, ControllerPad& pad) noexcept
    {
        m_Parts.Window.poll();
        pollEvents();
        const bool connected = m_Host[port].load(std::memory_order_relaxed);
        const PortContext context = m_Parts.Window.context(port);
        prepareTriggers(port, connected, pad.Analog[ControllerPad::LeftTrigger], pad.Analog[ControllerPad::RightTrigger]);
        {
            std::scoped_lock lock(m_PhysicalMutex);
            m_Physical[port] = connected ? pad : ControllerPad{};
        }
        m_Parts.Device.observe(pad, connected, m_Parts.Triggers.aim().Pressed);
        const GamepadLayout layout = m_Parts.Buttons.layout();
        const bool active = pad.Buttons != 0 || std::ranges::any_of(pad.Analog, [](std::uint8_t value)
        {
            return value != 0;
        });
        const GamepadSample sample = { .Port = port, .Device = m_Input.controller(port), .Connected = connected, .Active = active, .Gameplay = !context.Menu, .Bindings = layout.text() };
        m_Parts.Triggers.filter(sample, pad.Analog[ControllerPad::LeftTrigger], pad.Analog[ControllerPad::RightTrigger]);
        if (connected && !context.Menu)
        {
            Bindings::remap(layout, pad.Analog, pad.Buttons);
        }
        m_Parts.Response.axes(pad.LeftX, pad.LeftY, pad.RightX, pad.RightY);
        if (port != 0)
        {
            return;
        }
        // The motor follows the controller in use, once a frame, as the title reads its
        // first port.
        const bool playing = m_Input.focused() && !context.Menu && !m_Parts.Device.keyboardActive();
        m_Parts.Triggers.update(activeController(), layout.text(), playing);
        if (!context.DesktopAvailable)
        {
            m_Parts.Pad.suspend();
            return;
        }
        const KeyboardSample keys = m_Parts.Pad.sample(context.RelativePointer, context.Menu, context.TextEntry);
        // Not while an options page waits for a key to bind.
        const bool hide = keys.HideHUD && !m_Parts.Window.inputReserved();
        if (hide && !m_HideHeld)
        {
            m_HUDHidden.store(!m_HUDHidden.load(std::memory_order_relaxed), std::memory_order_relaxed);
        }
        m_HideHeld = hide;
        for (std::size_t i = 0; i < pad.Analog.size(); i++)
        {
            if (keys.Pad.Analog[i] != 0)
            {
                pad.Analog[i] = keys.Pad.Analog[i];
            }
        }
        pad.Buttons |= keys.Pad.Buttons;
        for (const auto axis : { &ControllerPad::LeftX, &ControllerPad::LeftY, &ControllerPad::RightX, &ControllerPad::RightY })
        {
            if (keys.Pad.*axis != 0)
            {
                pad.*axis = keys.Pad.*axis;
            }
        }
        if (keys.Used)
        {
            m_Parts.Device.desktop();
        }
    }

    void ControllerPorts::rumble(std::uint32_t port, std::uint16_t& low, std::uint16_t& high) noexcept
    {
        if (port == 0 && m_Parts.Device.keyboardActive())
        {
            low = 0;
            high = 0;
            return;
        }
        m_Parts.Response.rumble(low, high);
    }
}
