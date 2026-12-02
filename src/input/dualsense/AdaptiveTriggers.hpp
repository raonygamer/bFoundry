#pragma once
#include "TriggerGate.hpp"
#include "TriggerMotor.hpp"
#include <atomic>
#include <blackout/GamepadPrompts.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/WeaponEvents.hpp>
#include <mutex>

namespace input
{
    class AdaptiveTriggers
    {
    public:
        static void frame(const blackout::EventInfo& info);
        static blackout::TriggerGauges gauges();
        static blackout::AimPressure aim();
        static const blackout::GamepadEffects& effects();
        static bool publish(const blackout::ModAPI& api);
        static void release();
        static const blackout::WeaponEvents& weaponEvents();

    private:
        static AdaptiveTriggers s_Instance;
        const blackout::GamepadOutput* m_Output{};
        const blackout::ActiveGamepad* m_Pad{};
        const blackout::PointerInput* m_Pointer{};
        std::mutex m_StateMutex, m_MotorMutex;
        std::array<TriggerGate, 4> m_Ports{};
        TriggerMotor m_Motor;
        blackout::TriggerGauges m_Gauges{}, m_Presented{};
        std::atomic<blackout::AimPressure> m_Aim{};
        std::atomic<std::uint32_t> m_FeedbackDevice{};
        int m_ActivePort{}, m_Equipped{ -1 };
        std::uint64_t m_EquippedUntil{}, m_Sequence{};
        std::uint32_t m_Duration{};
        void equip(int weapon);
        void shot(int weapon, float interval);
        void filter(const blackout::GamepadSample& sample, std::uint8_t& left, std::uint8_t& right);
        blackout::TriggerGauges update(blackout::GamepadDevice device, const char* bindings, bool playing);
    };
}
