#include <foundry/input/dualsense/AdaptiveTriggers.hpp>

#include <foundry/black/Weapon.hpp>
#include <foundry/input/dualsense/TriggerSettings.hpp>
#include <foundry/input/dualsense/WeaponAim.hpp>

#include <foundry/host/Input.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace foundry::input
{
    namespace
    {
        /// The DualSense driver's trigger feedback bits: 0 and 1 a left and right wall, 2 and 3 the trigger at
        /// it.
        constexpr std::string_view TriggerFeedback = "black.dualsense.trigger_feedback";

        /// Reads the time base for trigger effects.
        ///
        /// @return Monotonic milliseconds since the clock epoch.
        std::uint64_t GetMilliseconds()
        {
            using namespace std::chrono;
            return static_cast<std::uint64_t>(duration_cast<std::chrono::milliseconds>(steady_clock::now().time_since_epoch()).count());
        }
    }

    AdaptiveTriggers::AdaptiveTriggers(foundry::host::Input& hostInput, const TriggerSettings& triggerSettings) noexcept :
        input(hostInput),
        settings(triggerSettings)
    {
    }

    AdaptiveTriggers::~AdaptiveTriggers()
    {
        std::scoped_lock lock(motorMutex);
        motor.Release(input);
    }

    void AdaptiveTriggers::Equip(std::int32_t weapon)
    {
        if (equipped != weapon)
        {
            duration = 0;
        }
        equipped = weapon;
        equippedUntil = GetMilliseconds() + 200;
    }

    void AdaptiveTriggers::Shot(const black::WeaponInstance& weapon, float interval)
    {
        if (!std::isfinite(interval) || interval <= 0.f || weapon.ID >= WeaponCount)
        {
            return;
        }
        std::scoped_lock lock(stateMutex);
        Equip(weapon.ID);
        sequence++;
        const TriggerProfile profile = settings.GetSelection(weapon.ID).Profile;
        float effectLength = interval * static_cast<float>(profile.Duration) * 10.f;
        if (profile.FireShape == FireMode::Kick && profile.Duration > 0)
        {
            effectLength = std::max(effectLength, std::min(45.f, interval * 500.f));
        }
        duration = static_cast<std::uint32_t>(std::clamp(effectLength, 0.f, 2000.f));
    }

    void AdaptiveTriggers::Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare, bool keyboard)
    {
        {
            std::scoped_lock lock(stateMutex);
            Equip(weapon.ID);
        }
        const AimPressure pressure = GetAim();
        if (!keyboard && pressure.Pressed)
        {
            WeaponAim::Apply(weapon, pressure.Zoom, previous, next, frameShare);
        }
    }

    void AdaptiveTriggers::Filter(const GamepadSample& sample, std::uint8_t& left, std::uint8_t& right)
    {
        if (sample.Port >= ports.size() || sample.Bindings.size() != 16)
        {
            return;
        }
        std::uint32_t feedback = 0;
        if (sample.Device.Device != 0 && sample.Device.Device == feedbackDevice.load(std::memory_order_relaxed) && sample.Gameplay && sample.Connected)
        {
            feedback = static_cast<std::uint32_t>(input.ControllerProperty(sample.Device.Device, TriggerFeedback));
        }
        std::scoped_lock lock(stateMutex);
        if (sample.Active && sample.Connected)
        {
            activePort = sample.Port;
        }
        const std::int32_t weapon = sample.Gameplay && sample.Connected ? equipped : -1;
        const TriggerSettings::Selection selected = settings.GetSelection(weapon);
        TriggerGauges portGauges = {};
        const AimPressure pressure = ports[sample.Port].Filter(sample, weapon, selected.Profile, selected.Effects ? feedback : 0, left, right, portGauges);
        if (activePort == sample.Port)
        {
            aim.store(pressure, std::memory_order_relaxed);
            gauges = portGauges;
        }
    }

    TriggerGauges AdaptiveTriggers::Update(const foundry::host::ControllerInfo& device, std::string_view bindings, bool playing)
    {
        const std::uint64_t now = GetMilliseconds();
        std::uint64_t shotSequence = 0;
        std::int32_t weapon = -1;
        std::uint32_t effectLength = 0;
        TriggerGauges latestGauges = {};
        {
            std::scoped_lock lock(stateMutex);
            weapon = now < equippedUntil ? equipped : -1;
            effectLength = duration;
            shotSequence = sequence;
            latestGauges = gauges;
        }
        const TriggerSettings::Selection selected = settings.GetSelection(weapon);
        std::scoped_lock lock(motorMutex);
        const std::uint32_t dualSense = device.Family == foundry::host::ControllerFamily::DualSense ? device.Device : 0;
        motor.Update(input, dualSense, playing && selected.Effects, bindings, selected.Profile, shotSequence, effectLength, now, latestGauges);
        feedbackDevice.store(motor.GetFeedbackDevice(), std::memory_order_relaxed);
        presented = latestGauges;
        return latestGauges;
    }

    TriggerGauges AdaptiveTriggers::GetGauges() const
    {
        std::scoped_lock lock(motorMutex);
        return presented;
    }
}
