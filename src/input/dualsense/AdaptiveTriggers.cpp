#include <blackout/input/dualsense/AdaptiveTriggers.hpp>

#include <blackout/fixes/WeaponLayout.hpp>
#include <blackout/input/dualsense/TriggerSettings.hpp>
#include <blackout/input/dualsense/WeaponAim.hpp>

#include <brunner/Input.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace blackout::input
{
    namespace
    {
        // The DualSense driver's trigger feedback bits: 0 and 1 a left and right wall, 2 and
        // 3 the trigger at it.
        constexpr std::string_view TriggerFeedback = "black.dualsense.trigger_feedback";

        std::uint64_t milliseconds()
        {
            using namespace std::chrono;
            return static_cast<std::uint64_t>(duration_cast<std::chrono::milliseconds>(steady_clock::now().time_since_epoch()).count());
        }
    }

    AdaptiveTriggers::AdaptiveTriggers(brunner::Input& input, const TriggerSettings& settings) noexcept :
        m_Input(input),
        m_Settings(settings)
    {
    }

    AdaptiveTriggers::~AdaptiveTriggers()
    {
        std::scoped_lock lock(m_MotorMutex);
        m_Motor.release(m_Input);
    }

    void AdaptiveTriggers::equip(std::int32_t weapon)
    {
        if (m_Equipped != weapon)
        {
            m_Duration = 0;
        }
        m_Equipped = weapon;
        m_EquippedUntil = milliseconds() + 200;
    }

    void AdaptiveTriggers::shot(const fixes::layout::WeaponInstance& weapon, float interval)
    {
        if (!std::isfinite(interval) || interval <= 0.f || weapon.ID >= WeaponCount)
        {
            return;
        }
        std::scoped_lock lock(m_StateMutex);
        equip(weapon.ID);
        m_Sequence++;
        const TriggerProfile profile = m_Settings.selection(weapon.ID).Profile;
        float duration = interval * static_cast<float>(profile.Duration) * 10.f;
        if (profile.FireShape == FireMode::Kick && profile.Duration > 0)
        {
            duration = std::max(duration, std::min(45.f, interval * 500.f));
        }
        m_Duration = static_cast<std::uint32_t>(std::clamp(duration, 0.f, 2000.f));
    }

    void AdaptiveTriggers::zoom(fixes::layout::WeaponInstance& weapon, float previous, float& next, float frameShare, bool keyboard)
    {
        {
            std::scoped_lock lock(m_StateMutex);
            equip(weapon.ID);
        }
        const AimPressure pressure = aim();
        if (!keyboard && pressure.Pressed)
        {
            WeaponAim::apply(weapon, pressure.Zoom, previous, next, frameShare);
        }
    }

    void AdaptiveTriggers::filter(const GamepadSample& sample, std::uint8_t& left, std::uint8_t& right)
    {
        if (sample.Port >= m_Ports.size() || sample.Bindings.size() != 16)
        {
            return;
        }
        std::uint32_t feedback = 0;
        if (sample.Device.Device != 0 && sample.Device.Device == m_FeedbackDevice.load(std::memory_order_relaxed) && sample.Gameplay && sample.Connected)
        {
            feedback = static_cast<std::uint32_t>(m_Input.controllerProperty(sample.Device.Device, TriggerFeedback));
        }
        std::scoped_lock lock(m_StateMutex);
        if (sample.Active && sample.Connected)
        {
            m_ActivePort = sample.Port;
        }
        const std::int32_t weapon = sample.Gameplay && sample.Connected ? m_Equipped : -1;
        const TriggerSettings::Selection selected = m_Settings.selection(weapon);
        TriggerGauges gauges = {};
        const AimPressure pressure = m_Ports[sample.Port].filter(sample, weapon, selected.Profile, selected.Effects ? feedback : 0, left, right, gauges);
        if (m_ActivePort == sample.Port)
        {
            m_Aim.store(pressure, std::memory_order_relaxed);
            m_Gauges = gauges;
        }
    }

    TriggerGauges AdaptiveTriggers::update(const brunner::ControllerInfo& device, std::string_view bindings, bool playing)
    {
        const std::uint64_t now = milliseconds();
        std::uint64_t sequence = 0;
        std::int32_t weapon = -1;
        std::uint32_t duration = 0;
        TriggerGauges gauges = {};
        {
            std::scoped_lock lock(m_StateMutex);
            weapon = now < m_EquippedUntil ? m_Equipped : -1;
            duration = m_Duration;
            sequence = m_Sequence;
            gauges = m_Gauges;
        }
        const TriggerSettings::Selection selected = m_Settings.selection(weapon);
        std::scoped_lock lock(m_MotorMutex);
        const std::uint32_t dualSense = device.Family == brunner::ControllerFamily::DualSense ? device.Device : 0;
        m_Motor.update(m_Input, dualSense, playing && selected.Effects, bindings, selected.Profile, sequence, duration, now, gauges);
        m_FeedbackDevice.store(m_Motor.feedbackDevice(), std::memory_order_relaxed);
        m_Presented = gauges;
        return gauges;
    }

    TriggerGauges AdaptiveTriggers::gauges() const
    {
        std::scoped_lock lock(m_MotorMutex);
        return m_Presented;
    }
}
