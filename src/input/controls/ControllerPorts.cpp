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
    using foundry::host::ControllerPad;

    decltype(ControllerPorts::Actions) ControllerPorts::Actions = {};

    std::uint16_t ControllerPorts::GetActions(std::uint32_t port) noexcept
    {
        return port < PortCount ? Actions[port].load(std::memory_order_relaxed) : 0;
    }

    ControllerPorts::ControllerPorts(foundry::host::Input& hostInput, const Parts& components) noexcept :
        input(hostInput),
        parts(components)
    {
        for (auto& actions : Actions)
            actions.store(0, std::memory_order_relaxed);
    }

    void ControllerPorts::PollEvents()
    {
        std::scoped_lock lock(eventMutex);
        std::array<foundry::host::ControllerEvent, 64> events;
        while (const std::size_t count = input.TakeControllerEvents(events))
        {
            for (std::size_t i = 0; i < count; i++)
            {
                parts.Device.Gamepad(events[i]);
                parts.Gyro.Receive(events[i]);
            }
            if (count < events.size())
            {
                break;
            }
        }
        const bool sensorsWanted = parts.Gyro.IsEnabled();
        if (sensorsWanted != sensors)
        {
            sensors = sensorsWanted;
            input.SetMotionSensors(sensorsWanted);
        }
    }

    foundry::host::ControllerInfo ControllerPorts::GetActiveController() const
    {
        const std::uint32_t selected = parts.Device.GetSelectedGamepad();
        for (std::uint32_t port = 0; selected != 0 && port < PortCount; port++)
        {
            const foundry::host::ControllerInfo info = input.Controller(port);
            if (info.Device == selected)
            {
                return info;
            }
        }
        return input.Controller(0);
    }

    foundry::host::ControllerPad ControllerPorts::GetActivePad() const
    {
        const foundry::host::ControllerInfo active = GetActiveController();
        std::uint32_t port = 0;
        for (std::uint32_t i = 0; active.Device != 0 && i < PortCount; i++)
        {
            if (input.Controller(i).Device == active.Device)
            {
                port = i;
            }
        }
        std::scoped_lock lock(physicalMutex);
        return physical[port];
    }

    ButtonMask ControllerPorts::GetPressedButtons() const
    {
        const auto active = GetActiveController();
        for (std::uint32_t port = 0; active.Device && port < PortCount; ++port)
        {
            if (input.Controller(port).Device != active.Device)
                continue;
            const auto extra = parts.Buttons.GetExtra(port);
            std::scoped_lock lock(physicalMutex);
            return BindingResolver::Pressed(physical[port], 64) | extra;
        }
        return 0;
    }

    std::int32_t ControllerPorts::GetPressed() const
    {
        const ControllerPad pad = GetActivePad();
        for (std::int32_t i = 0; i < 16; i++)
        {
            if (Held(pad, i))
            {
                return i;
            }
        }
        return -1;
    }

    bool ControllerPorts::Held(std::int32_t button) const
    {
        return button >= 0 && button < 16 && Held(GetActivePad(), button);
    }

    bool ControllerPorts::Held(const foundry::host::ControllerPad& pad, std::int32_t button) noexcept
    {
        // Past a quarter of the analog buttons' travel.
        return button < 8 ? pad.Analog[button] >= 64 : (pad.Buttons >> (button - 8) & 1) != 0;
    }

    void ControllerPorts::PrepareTriggers(std::uint32_t port, bool connected, std::uint8_t& left, std::uint8_t& right)
    {
        std::atomic<std::uint8_t>& portRested = rested[port];
        if (!connected)
        {
            portRested.store(0, std::memory_order_relaxed);
            return;
        }
        std::uint8_t armed = portRested.load(std::memory_order_relaxed);
        if (armed == 3)
        {
            return;
        }
        constexpr std::uint8_t Release = 0x20;
        const std::uint8_t released = (left <= Release ? 1 : 0) | (right <= Release ? 2 : 0);
        if ((released & ~armed) != 0)
        {
            armed = portRested.fetch_or(released, std::memory_order_relaxed) | released;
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
        if (!reported.exchange(true, std::memory_order_relaxed))
        {
            Logger::Debug("input: port {} trigger held at connect, ignored until released", port + 1);
        }
    }

    bool ControllerPorts::IsConnected(std::uint32_t port, bool controller) noexcept
    {
        if (port < PortCount)
        {
            host[port].store(controller, std::memory_order_relaxed);
        }
        return controller || port == 0;
    }

    void ControllerPorts::Filter(std::uint32_t port, ControllerPad& pad) noexcept
    {
        if (port >= PortCount)
        {
            return;
        }
        Map(port, pad);
        if (captured.load(std::memory_order_relaxed) != 0)
        {
            pad = {};
        }
        std::uint16_t actions = static_cast<std::uint16_t>(pad.Buttons << 8);
        for (unsigned button = 0; button < pad.Analog.size(); ++button)
        {
            if (Held(pad, button))
                actions |= static_cast<std::uint16_t>(1u << button);
        }
        Actions[port].store(actions, std::memory_order_relaxed);
    }

    void ControllerPorts::Map(std::uint32_t port, ControllerPad& pad) noexcept
    {
        parts.Window.Poll();
        PollEvents();
        const bool connected = host[port].load(std::memory_order_relaxed);
        const PortContext context = parts.Window.Context(port);
        PrepareTriggers(port, connected, pad.Analog[ControllerPad::LeftTrigger], pad.Analog[ControllerPad::RightTrigger]);
        {
            std::scoped_lock lock(physicalMutex);
            if (connected)
            {
                parts.Device.Observe(pad, physical[port]);
            }
            physical[port] = connected ? pad : ControllerPad{};
        }
        const GamepadLayout layout = parts.Buttons.GetTriggerLayout();
        const bool active = pad.Buttons != 0 || std::ranges::any_of(pad.Analog, [](std::uint8_t value)
        {
            return value != 0;
        });
        const GamepadSample sample = { .Port = port, .Device = input.Controller(port), .Connected = connected, .Active = active, .Gameplay = !context.Menu, .Bindings = layout.GetText() };
        parts.Triggers.Filter(sample, pad.Analog[ControllerPad::LeftTrigger], pad.Analog[ControllerPad::RightTrigger]);
        const bool focused = input.IsFocused();
        const bool gameplay = focused && !context.Menu && !context.TextEntry && !parts.Window.IsInputReserved() && captured.load(std::memory_order_relaxed) == 0;
        const bool desktop = !port && context.DesktopAvailable && parts.Pad.IsReady();
        const bool doubleTap = sample.Device.Touchpads && (!gameplay || parts.Buttons.HasDoubleTap() || ModAction::Uses(PadInput::DoubleTap));
        const auto extra = parts.Device.Extra(sample.Device.Device, doubleTap, focused);
        const auto resolved = parts.Buttons.Filter(port, sample.Device.Device, desktop ? &parts.Pad.GetKeys() : nullptr, desktop ? &parts.Pad.GetMapping() : nullptr, pad, extra, gameplay);
        parts.Response.Axes(pad.LeftX, pad.LeftY, pad.RightX, pad.RightY);
        if (port != 0)
        {
            return;
        }
        // The motor follows the controller in use, once a frame, as the title reads its
        // first port.
        const bool playing = input.IsFocused() && !context.Menu && !parts.Device.IsKeyboardActive();
        parts.Triggers.Update(GetActiveController(), layout.GetText(), playing);
        if (!context.DesktopAvailable)
        {
            parts.Pad.Suspend();
            return;
        }
        const KeyboardSample keys = parts.Pad.Resolved(context.RelativePointer, context.Menu, context.TextEntry, gameplay && desktop ? std::optional(resolved.Actions) : std::nullopt);
        // Not while an options page waits for a key to bind.
        const bool hide = keys.HideHUD && !parts.Window.IsInputReserved();
        if (hide && !hideHeld)
        {
            hudHidden.store(!hudHidden.load(std::memory_order_relaxed), std::memory_order_relaxed);
        }
        hideHeld = hide;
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
        if (keys.Used || resolved.Consumed.any())
        {
            parts.Device.Desktop();
        }
    }

    void ControllerPorts::Rumble(std::uint32_t port, std::uint16_t& low, std::uint16_t& high) noexcept
    {
        if (port == 0 && parts.Device.IsKeyboardActive())
        {
            low = 0;
            high = 0;
            return;
        }
        parts.Response.Rumble(low, high);
    }
}
