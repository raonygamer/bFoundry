#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerGate.hpp>
#include <foundry/input/dualsense/TriggerMotor.hpp>

#include <array>
#include <atomic>
#include <mutex>

namespace runner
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

    // The DualSense's adaptive triggers, as the weapon in hand sets them: each port's
    // triggers gated at their walls as the title reads them, the motor's effects following
    // the weapon and its shots, and the aim trigger's pull zooming the sight. Thread-safe.
    class FOUNDRY_API AdaptiveTriggers
    {
    public:
        AdaptiveTriggers(runner::Input& hostInput, const TriggerSettings& triggerSettings) noexcept;
        ~AdaptiveTriggers();
        AdaptiveTriggers(const AdaptiveTriggers&) = delete;
        AdaptiveTriggers& operator=(const AdaptiveTriggers&) = delete;

        // Gates the port's triggers, left and right, as the title reads them.
        void Filter(const GamepadSample& sample, std::uint8_t& left, std::uint8_t& right);

        // Sets the motor for device, the controller in use, each frame: playing, the game is
        // in play with the controller.
        TriggerGauges Update(const runner::ControllerInfo& device, std::string_view bindings, bool playing);

        // The gauges as last updated, for the HUD.
        TriggerGauges GetGauges() const;

        AimPressure GetAim() const noexcept
        {
            return aim.load(std::memory_order_relaxed);
        }

        // The weapon's zoom moving from previous to next in a step of frameShare of the
        // console's: the weapon is in hand, and the aim trigger's pull sets its zoom.
        void Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare, bool keyboard);

        // The weapon fired, interval seconds before it may again.
        void Shot(const black::WeaponInstance& weapon, float interval);

    private:
        // The weapon is in hand. Needs stateMutex.
        void Equip(std::int32_t weapon);

        runner::Input& input;
        const TriggerSettings& settings;
        std::mutex stateMutex;
        mutable std::mutex motorMutex;
        // One for each of the console's ports.
        std::array<TriggerGate, 4> ports = {};
        TriggerMotor motor;
        TriggerGauges gauges = {};
        TriggerGauges presented = {};
        std::atomic<AimPressure> aim = AimPressure{};
        std::atomic<std::uint32_t> feedbackDevice = 0;
        std::uint32_t activePort = 0;
        std::int32_t equipped = -1;
        std::uint64_t equippedUntil = 0;
        std::uint64_t sequence = 0;
        std::uint32_t duration = 0;
    };
}
