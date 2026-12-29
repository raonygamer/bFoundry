#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerGate.hpp>
#include <foundry/input/dualsense/TriggerMotor.hpp>

#include <array>
#include <atomic>
#include <mutex>

namespace foundry::host
{
    class Input;
}

namespace black
{
    struct WeaponInstance;
}

namespace foundry::input
{
    class TriggerSettings;

    /// The DualSense's adaptive triggers, as the weapon in hand sets them: each port's triggers gated at their
    /// walls as the title reads them, the motor's effects following the weapon and its shots, and the aim
    /// trigger's pull zooming the sight. Thread-safe.
    class FOUNDRY_API AdaptiveTriggers
    {
    public:
        /// Connects controller output to the live trigger profiles.
        ///
        /// @param hostInput Borrowed host input and effect service.
        /// @param triggerSettings Profile source retained for the controller lifetime.
        AdaptiveTriggers(foundry::host::Input& hostInput, const TriggerSettings& triggerSettings) noexcept;
        /// Requests neutral effects on the last active controller.
        ~AdaptiveTriggers();
        /// Keeps one owner of motor output and port state.
        AdaptiveTriggers(const AdaptiveTriggers&) = delete;
        /// Keeps one owner of motor output and port state.
        AdaptiveTriggers& operator=(const AdaptiveTriggers&) = delete;

        /// Gates the pressures and publishes aim for the active port. Invalid ports or layouts leave the report
        /// unchanged.
        ///
        /// @param sample Connection, gameplay state and physical bindings.
        /// @param left Left pressure adjusted in place.
        /// @param right Right pressure adjusted in place.
        void Filter(const GamepadSample& sample, std::uint8_t& left, std::uint8_t& right);

        /// Advances motor effects for the active controller and publishes HUD feedback.
        ///
        /// @param device Host controller in use.
        /// @param bindings Sixteen physical bindings in action order.
        /// @param playing Whether the player is using a controller in gameplay.
        /// @return Current left and right gauges.
        TriggerGauges Update(const foundry::host::ControllerInfo& device, std::string_view bindings, bool playing);

        /// Snapshots the last motor update.
        ///
        /// @return Both physical gauges for the HUD.
        TriggerGauges GetGauges() const;

        /// Samples the active port's latest aim pressure.
        ///
        /// @return Normalized zoom and actuation state.
        AimPressure GetAim() const noexcept
        {
            return aim.load(std::memory_order_relaxed);
        }

        /// Refreshes the equipped profile and applies pressure-sensitive zoom for controller input.
        ///
        /// @param weapon Game instance currently held by the local player.
        /// @param previous Magnification before the update.
        /// @param next Magnification proposed by the game, adjusted in place.
        /// @param frameShare Elapsed fraction of a console frame.
        /// @param keyboard Whether desktop input owns aim.
        void Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare, bool keyboard);

        /// Records a simulated event and derives its pulse length. Ignores unknown profiles and invalid
        /// intervals.
        ///
        /// @param weapon Current game instance.
        /// @param interval Positive finite seconds until the next permitted event.
        void Shot(const black::WeaponInstance& weapon, float interval);

    private:
        /// Refreshes the active profile and clears stale pulses on changes.
        ///
        /// @note Caller holds stateMutex.
        /// @param weapon Game profile index.
        void Equip(std::int32_t weapon);

        foundry::host::Input& input;     ///< Host device properties and motor output.
        const TriggerSettings& settings; ///< Borrowed profile source.
        std::mutex stateMutex;           ///< Guards trigger gates, equipment deadlines and event sequencing.
        mutable std::mutex motorMutex;   ///< Serializes motor output, release and HUD snapshots.
        /// One for each of the console's ports.
        std::array<TriggerGate, 4> ports = {};
        TriggerMotor motor;                            ///< Controller report and pulse state.
        TriggerGauges gauges = {};                     ///< Last pressure sample from the active port.
        TriggerGauges presented = {};                  ///< Gauges including the most recent delivered effects.
        std::atomic<AimPressure> aim = AimPressure{};  ///< Active aim state shared with camera hooks.
        std::atomic<std::uint32_t> feedbackDevice = 0; ///< Device whose feedback matches the active motor output.
        std::uint32_t activePort = 0;                  ///< Port most recently reporting a button or trigger.
        std::int32_t equipped = -1;                    ///< Latest game profile index or -1 before any update.
        std::uint64_t equippedUntil = 0;               ///< Monotonic millisecond deadline for applying the profile to motor output.
        std::uint64_t sequence = 0;                    ///< Count of accepted simulated events.
        std::uint32_t duration = 0;                    ///< Pulse length in milliseconds for the latest event.
    };
}
