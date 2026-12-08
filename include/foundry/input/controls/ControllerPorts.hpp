#pragma once

#include <foundry/Export.hpp>

#include <runner/Input.hpp>

#include <array>
#include <atomic>
#include <mutex>

namespace foundry::input
{
    class ActiveDevice;
    class AdaptiveTriggers;
    class Bindings;
    class ControllerSettings;
    class DesktopWindow;
    class GyroSettings;
    class KeyboardPad;

    // The console's ports as the title reads them: a host's controller on each, its triggers
    // let go once before they count and gated by the adaptive triggers, its buttons moved as
    // bound outside the menus, its sticks' dead zone as set; and the keyboard and mouse
    // joined with the first port, which always shows a controller. The controllers' events
    // are taken in as the title reads them. bRunner calls it on the title's threads.
    class FOUNDRY_API ControllerPorts final : public runner::ControllerFilter
    {
    public:
        struct Parts
        {
            ActiveDevice& Device;
            Bindings& Buttons;
            AdaptiveTriggers& Triggers;
            const ControllerSettings& Response;
            KeyboardPad& Pad;
            DesktopWindow& Window;
            GyroSettings& Gyro;
        };

        ControllerPorts(runner::Input& input, const Parts& parts) noexcept;

        bool connected(std::uint32_t port, bool controller) noexcept override;
        void filter(std::uint32_t port, runner::ControllerPad& pad) noexcept override;
        void rumble(std::uint32_t port, std::uint16_t& low, std::uint16_t& high) noexcept override;

        // Takes in the controllers' events, and turns their sensors on while the gyro aims.
        void pollEvents();

        // The button held on the controller in use, by GamepadLayout's order, or -1.
        std::int32_t pressed() const;
        // Whether the button, by GamepadLayout's order, is held on the controller in use.
        bool held(std::int32_t button) const;

        // The host's controller in use, or the first port's.
        runner::ControllerInfo activeController() const;
        // The controller in use's buttons and sticks, as it reported them.
        runner::ControllerPad activePad() const;

        // What captures the ports: a scene that takes the input, or the debug overlay's free
        // camera, which flies by the keyboard and mouse.
        enum class Capturer : std::uint8_t
        {
            Scenes = 1u << 0,
            FreeCamera = 1u << 1
        };

        // While any captures them, the title reads nothing on any port, the keyboard's
        // included; what the controllers report is still taken in.
        void setCaptured(Capturer by, bool captured) noexcept
        {
            const auto bit = static_cast<std::uint8_t>(by);
            if (captured)
            {
                m_Captured.fetch_or(bit, std::memory_order_relaxed);
            }
            else
            {
                m_Captured.fetch_and(static_cast<std::uint8_t>(~bit), std::memory_order_relaxed);
            }
        }

        // Whether the player hid the HUD, with the key bound to it, which shows it again.
        bool hudHidden() const noexcept
        {
            return m_HUDHidden.load(std::memory_order_relaxed);
        }

    private:
        static constexpr std::uint32_t PortCount = 4;

        // Zeroes a trigger reported pulled before it has been let go since its controller
        // connected, as a new controller can.
        void map(std::uint32_t port, runner::ControllerPad& pad) noexcept;
        void prepareTriggers(std::uint32_t port, bool connected, std::uint8_t& left, std::uint8_t& right);
        static bool held(const runner::ControllerPad& pad, std::int32_t button) noexcept;

        runner::Input& m_Input;
        Parts m_Parts;
        // The triggers let go on each port, bit 0 the left.
        std::array<std::atomic<std::uint8_t>, PortCount> m_Rested = {};
        std::atomic<bool> m_Reported = false;
        // Whether a host's controller is on each port, as last asked.
        std::array<std::atomic<bool>, PortCount> m_Host = {};
        mutable std::mutex m_PhysicalMutex;
        std::array<runner::ControllerPad, PortCount> m_Physical = {};
        std::mutex m_EventMutex;
        bool m_Sensors = false;
        std::atomic<bool> m_HUDHidden = false;
        // Capturer bits.
        std::atomic<std::uint8_t> m_Captured = 0;
        // Whether the key that hides the HUD was held, as the first port was last read.
        bool m_HideHeld = false;
    };
}
