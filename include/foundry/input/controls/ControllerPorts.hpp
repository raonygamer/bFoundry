#pragma once

#include <foundry/Export.hpp>
#include <foundry/input/controls/Chord.hpp>

#include <foundry/host/Input.hpp>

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

    /// The console's ports as the title reads them: a host's controller on each, its triggers let go once before
    /// they count and gated by the adaptive triggers, its buttons moved as bound outside the menus, its sticks'
    /// dead zone as set; and the keyboard and mouse joined with the first port, which always shows a controller.
    /// The controllers' events are taken in as the title reads them. bRunner calls it on the title's threads.
    class FOUNDRY_API ControllerPorts final : public foundry::host::ControllerFilter
    {
    public:
        /// Borrowed services for converting host events into title reports.
        struct Parts
        {
            ActiveDevice& Device;               ///< Tracks the controller or desktop used last.
            Bindings& Buttons;                  ///< Maps physical controls onto title actions.
            AdaptiveTriggers& Triggers;         ///< Gates pressure and sends controller effects.
            const ControllerSettings& Response; ///< Stick, dead zone and vibration adjustments.
            KeyboardPad& Pad;                   ///< Desktop input presented on port zero.
            DesktopWindow& Window;              ///< Supplies focus, menu and pointer modes.
            GyroSettings& Gyro;                 ///< Receives motion readings while sensors are enabled.
        };

        /// Connects the report filter to the host and input services.
        ///
        /// @param hostInput Host event and controller access borrowed for this filter's lifetime.
        /// @param components Services retained by reference until the filter is removed.
        ControllerPorts(foundry::host::Input& hostInput, const Parts& components) noexcept;

        /// Records the physical connection for later reports.
        ///
        /// @param port Zero-based console port.
        /// @param controller Whether the host has a physical controller on the port.
        /// @return True on port zero even when empty, otherwise the host connection state.
        bool IsConnected(std::uint32_t port, bool controller) noexcept override;
        /// Maps the report, clearing it for the title during capture. Ignores out-of-range ports.
        ///
        /// @param port Zero-based console port.
        /// @param pad Physical report replaced by the mapped title state.
        void Filter(std::uint32_t port, foundry::host::ControllerPad& pad) noexcept override;
        /// Applies configured vibration strength and mutes the first pad during desktop input.
        ///
        /// @param port Zero-based console port.
        /// @param low Low-frequency motor request, scaled in place.
        /// @param high High-frequency motor request, scaled in place.
        void Rumble(std::uint32_t port, std::uint16_t& low, std::uint16_t& high) noexcept override;

        /// Takes in the controllers' events, and turns their sensors on while the gyro aims.
        void PollEvents();

        /// Finds the first held physical button.
        ///
        /// @return Button index in GamepadLayout order or -1.
        std::int32_t GetPressed() const;

        /// @return Every held button or recognized gesture on the active physical controller.
        ButtonMask GetPressedButtons() const;
        /// Queries a button on the selected controller.
        ///
        /// @param button Index in GamepadLayout order.
        /// @return False for an invalid or released button.
        bool Held(std::int32_t button) const;

        /// Resolves the most recently used controller.
        ///
        /// @return Selected connection or the first port's information when absent.
        foundry::host::ControllerInfo GetActiveController() const;
        /// Reads the selected controller before action remapping.
        ///
        /// @return A snapshot after initial trigger suppression, empty for an unconnected pad.
        foundry::host::ControllerPad GetActivePad() const;

        /// @param port Console port.
        /// @return Latest buttons as delivered to BLACK in GamepadLayout order, or zero for an absent port.
        static std::uint16_t GetActions(std::uint32_t port) noexcept;

        /// Independent reasons for suppressing all title input.
        enum class Capturer : std::uint8_t
        {
            Scenes = 1u << 0,    ///< An interactive runtime scene owns input.
            FreeCamera = 1u << 1 ///< The debug camera is using desktop controls.
        };

        /// Adds or releases one capture request. Reports still update while the title receives neutral input.
        ///
        /// @param by Owner changing its capture request.
        /// @param capture Whether this owner needs exclusive input.
        void SetCaptured(Capturer by, bool capture) noexcept
        {
            const auto bit = static_cast<std::uint8_t>(by);
            if (capture)
            {
                captured.fetch_or(bit, std::memory_order_relaxed);
            }
            else
            {
                captured.fetch_and(static_cast<std::uint8_t>(~bit), std::memory_order_relaxed);
            }
        }

        /// Reads the HUD toggle state.
        ///
        /// @return True between the hide and restore key presses.
        bool IsHUDHidden() const noexcept
        {
            return hudHidden.load(std::memory_order_relaxed);
        }

        /// Sets the state the HUD key toggles.
        ///
        /// @param hidden Whether the HUD stays hidden.
        void SetHUDHidden(bool hidden) noexcept
        {
            hudHidden.store(hidden, std::memory_order_relaxed);
        }

    private:
        static constexpr std::uint32_t PortCount = 4; ///< Number of controller slots exposed by the console.

        /// Combines remapped physical state with desktop input on port zero.
        ///
        /// @param port Zero-based console port.
        /// @param pad Physical report replaced by the mapped title state.
        void Map(std::uint32_t port, foundry::host::ControllerPad& pad) noexcept;
        /// Suppresses each trigger until it rests once after connection.
        ///
        /// @param port Zero-based console port.
        /// @param connected Current host connection state.
        /// @param left Left pressure filtered in place.
        /// @param right Right pressure filtered in place.
        void PrepareTriggers(std::uint32_t port, bool connected, std::uint8_t& left, std::uint8_t& right);
        /// Tests a valid physical button in a snapshot.
        ///
        /// @param pad Physical report.
        /// @param button Valid GamepadLayout button index.
        /// @return True for pressure of at least 64 or a set digital bit.
        static bool Held(const foundry::host::ControllerPad& pad, std::int32_t button) noexcept;

        foundry::host::Input& input; ///< Borrowed host event queue and controller inventory.
        Parts parts;                 ///< Services used to translate each report.
        /// The triggers let go on each port, bit 0 the left.
        std::array<std::atomic<std::uint8_t>, PortCount> rested = {};
        static std::array<std::atomic<std::uint16_t>, PortCount> Actions; ///< Last logical button samples, including the keyboard.
        std::atomic<bool> reported = false;                               ///< Suppresses repeated diagnostics for triggers held at connection.
        /// Whether a host's controller is on each port, as last asked.
        std::array<std::atomic<bool>, PortCount> host = {};
        mutable std::mutex physicalMutex;                                  ///< Protects snapshots read from outside the filter.
        std::array<foundry::host::ControllerPad, PortCount> physical = {}; ///< Most recent physical reports before remapping.
        std::mutex eventMutex;                                             ///< Serializes draining controller events and changing sensor state.
        bool sensors = false;                                              ///< Last motion sensor enablement sent to the host.
        std::atomic<bool> hudHidden = false;                               ///< Visibility override toggled by the keyboard.
        /// Capturer bits.
        std::atomic<std::uint8_t> captured = 0;
        /// Whether the key that hides the HUD was held, as the first port was last read.
        bool hideHeld = false;
    };
}
