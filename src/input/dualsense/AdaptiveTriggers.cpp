#include "AdaptiveTriggers.hpp"
#include "TriggerSettings.hpp"
#include "WeaponAim.hpp"
#include "input/controls/Bindings.hpp"
#include <algorithm>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/WeaponEvents.hpp>
#include <chrono>
#include <cmath>

namespace input
{
    namespace
    {
        std::uint64_t clockNow()
        {
            using namespace std::chrono;
            return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        }
    }

    AdaptiveTriggers AdaptiveTriggers::s_Instance;

    void AdaptiveTriggers::equip(int weapon)
    {
        if (m_Equipped != weapon)
            m_Duration = 0;
        m_Equipped = weapon;
        m_EquippedUntil = clockNow() + 200;
    }

    void AdaptiveTriggers::shot(int weapon, float interval)
    {
        if (!std::isfinite(interval) || interval <= 0 || static_cast<unsigned>(weapon) >= WeaponCount)
            return;
        std::lock_guard lock(m_StateMutex);
        equip(weapon);
        ++m_Sequence;
        auto profile = TriggerSettings::selection(weapon).Profile;
        float duration = interval * profile.Duration * 10.f;
        if (profile.FireShape == FireMode::Kick && profile.Duration > 0)
            duration = std::max(duration, std::min(45.f, interval * 500.f));
        m_Duration = std::uint32_t(std::clamp(duration, 0.f, 2000.f));
    }

    void AdaptiveTriggers::filter(const blackout::GamepadSample& sample, std::uint8_t& left, std::uint8_t& right)
    {
        if (static_cast<unsigned>(sample.Port) >= m_Ports.size() || !sample.Bindings)
            return;
        unsigned feedback = 0;
        if (sample.Device.ID && sample.Device.ID == m_FeedbackDevice.load() && sample.Gameplay && sample.Connected)
            feedback = static_cast<unsigned>(m_Output->property(sample.Device.ID, "black.dualsense.trigger_feedback"));
        std::lock_guard lock(m_StateMutex);
        if (sample.Active && sample.Connected)
            m_ActivePort = sample.Port;
        const int weapon = sample.Gameplay && sample.Connected ? m_Equipped : -1;
        auto selected = TriggerSettings::selection(weapon);
        blackout::TriggerGauges gauges{};
        auto aim = m_Ports[sample.Port].filter(sample, weapon, selected.Profile, selected.Effects ? feedback : 0, left, right, gauges);
        if (m_ActivePort == sample.Port)
        {
            m_Aim = aim;
            m_Gauges = gauges;
        }
    }

    blackout::TriggerGauges AdaptiveTriggers::update(blackout::GamepadDevice device, const char* bindings, bool playing)
    {
        std::uint64_t now = clockNow(), sequence;
        int weapon;
        std::uint32_t duration;
        blackout::TriggerGauges gauges;
        {
            std::lock_guard lock(m_StateMutex);
            weapon = now < m_EquippedUntil ? m_Equipped : -1;
            duration = m_Duration;
            sequence = m_Sequence;
            gauges = m_Gauges;
        }
        auto selected = TriggerSettings::selection(weapon);
        std::lock_guard lock(m_MotorMutex);
        m_Motor.update(*m_Output, device.Family == blackout::GamepadFamily::DualSense ? device.ID : 0, playing && selected.Effects, bindings, selected.Profile, sequence, duration, now, gauges);
        m_FeedbackDevice = m_Motor.feedbackDevice();
        m_Presented = gauges;
        return gauges;
    }

    void AdaptiveTriggers::frame(const blackout::EventInfo& info)
    {
        if (info.Type != blackout::Event::Frame && info.Type != blackout::Event::FocusLost)
            return;
        const auto menu = *retail::MenuRequest::Current;
        const bool playing = info.Gameplay && info.Focused && !(menu && menu->Page[0]) && !s_Instance.m_Pointer->keyboardActive();
        s_Instance.update(s_Instance.m_Pad->read(), Bindings::layout().Keys, playing);
    }

    blackout::TriggerGauges AdaptiveTriggers::gauges()
    {
        std::lock_guard lock(s_Instance.m_MotorMutex);
        return s_Instance.m_Presented;
    }

    const blackout::WeaponEvents& AdaptiveTriggers::weaponEvents()
    {
        static constexpr blackout::WeaponEvents s_Weapons{
            [](std::uint32_t address, float previous, float& next, float frameShare, bool keyboard)
        {
            blackout::GPointer<retail::WeaponInstance> weapon(address);
            if (!weapon)
                return;
            {
                std::lock_guard lock(s_Instance.m_StateMutex);
                s_Instance.equip(weapon->ID);
            }
            const auto aim = s_Instance.m_Aim.load();
            if (!keyboard && aim.Pressed)
                WeaponAim::apply(*weapon, aim.Zoom, previous, next, frameShare);
        },
            [](std::uint32_t address, float interval)
        {
            if (auto weapon = blackout::GPointer<const retail::WeaponInstance>(address))
                s_Instance.shot(weapon->ID, interval);
        }
        };
        return s_Weapons;
    }

    blackout::AimPressure AdaptiveTriggers::aim()
    {
        return s_Instance.m_Aim.load();
    }

    bool AdaptiveTriggers::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::GamepadOutput> output(api, blackout::GamepadOutputService);
        blackout::ServiceRef<blackout::ActiveGamepad> pad(api, blackout::ActiveGamepadService);
        blackout::ServiceRef<blackout::PointerInput> pointer(api, blackout::PointerInputService);
        if (!output || !pad || !pointer || !blackout::bindGuestMemory(api))
            return false;
        auto& self = s_Instance;
        self.m_Output = &*output;
        self.m_Pointer = &*pointer;
        self.m_Pad = &*pad;
        return api.publishService(blackout::WeaponEventsService, &weaponEvents()) && api.publishService(blackout::GamepadEffectsService, &effects());
    }

    const blackout::GamepadEffects& AdaptiveTriggers::effects()
    {
        static constexpr blackout::GamepadEffects s_Effects{
            [](const blackout::GamepadSample& sample, std::uint8_t& left, std::uint8_t& right)
        {
            s_Instance.filter(sample, left, right);
        },
            [](blackout::GamepadDevice device, const char* bindings, bool playing)
        {
            return s_Instance.update(device, bindings, playing);
        },
            aim
        };
        return s_Effects;
    }

    void AdaptiveTriggers::release()
    {
        auto& self = s_Instance;
        std::lock_guard lock(self.m_MotorMutex);
        if (self.m_Output)
            self.m_Motor.release(*self.m_Output);
        self.m_Output = nullptr;
    }
}
