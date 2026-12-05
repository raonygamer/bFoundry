#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerGate.hpp>
#include <blackout/input/dualsense/TriggerMotor.hpp>

#include <array>
#include <atomic>
#include <mutex>

namespace brunner
{
    class Input;
}

namespace blackout::fixes::layout
{
    struct WeaponInstance;
}

namespace blackout::input
{
    class TriggerSettings;

    // The DualSense's adaptive triggers, as the weapon in hand sets them: each port's
    // triggers gated at their walls as the title reads them, the motor's effects following
    // the weapon and its shots, and the aim trigger's pull zooming the sight. Thread-safe.
    class BLACKOUT_API AdaptiveTriggers
    {
    public:
        AdaptiveTriggers(brunner::Input& input, const TriggerSettings& settings) noexcept;
        ~AdaptiveTriggers();
        AdaptiveTriggers(const AdaptiveTriggers&) = delete;
        AdaptiveTriggers& operator=(const AdaptiveTriggers&) = delete;

        // Gates the port's triggers, left and right, as the title reads them.
        void filter(const GamepadSample& sample, std::uint8_t& left, std::uint8_t& right);

        // Sets the motor for device, the controller in use, each frame: playing, the game is
        // in play with the controller.
        TriggerGauges update(const brunner::ControllerInfo& device, std::string_view bindings, bool playing);

        // The gauges as last updated, for the HUD.
        TriggerGauges gauges() const;

        AimPressure aim() const noexcept
        {
            return m_Aim.load(std::memory_order_relaxed);
        }

        // The weapon's zoom moving from previous to next in a step of frameShare of the
        // console's: the weapon is in hand, and the aim trigger's pull sets its zoom.
        void zoom(fixes::layout::WeaponInstance& weapon, float previous, float& next, float frameShare, bool keyboard);

        // The weapon fired, interval seconds before it may again.
        void shot(const fixes::layout::WeaponInstance& weapon, float interval);

    private:
        // The weapon is in hand. Needs m_StateMutex.
        void equip(std::int32_t weapon);

        brunner::Input& m_Input;
        const TriggerSettings& m_Settings;
        std::mutex m_StateMutex;
        mutable std::mutex m_MotorMutex;
        // One for each of the console's ports.
        std::array<TriggerGate, 4> m_Ports = {};
        TriggerMotor m_Motor;
        TriggerGauges m_Gauges = {};
        TriggerGauges m_Presented = {};
        std::atomic<AimPressure> m_Aim = AimPressure{};
        std::atomic<std::uint32_t> m_FeedbackDevice = 0;
        std::uint32_t m_ActivePort = 0;
        std::int32_t m_Equipped = -1;
        std::uint64_t m_EquippedUntil = 0;
        std::uint64_t m_Sequence = 0;
        std::uint32_t m_Duration = 0;
    };
}
