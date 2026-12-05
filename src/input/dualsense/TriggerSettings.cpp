#include <blackout/input/dualsense/TriggerSettings.hpp>

#include <blackout/settings/Settings.hpp>

#include <algorithm>
#include <format>

namespace blackout::input
{
    namespace
    {
        constexpr std::string_view Section = "adaptive_triggers";

        std::string section(const Weapon& weapon)
        {
            return std::format("weapon_triggers.{}", weapon.Key);
        }

        std::int32_t cycle(std::int32_t value, std::int32_t step, std::int32_t count)
        {
            return (value + count + step % count) % count;
        }
    }

    TriggerSettings::TriggerSettings(Settings& settings) :
        m_Settings(settings)
    {
        m_Enabled = m_Settings.flag(Section, "enabled", true);
        m_CrossBreak = m_Settings.flag(Section, "kick_across_fire_point", true);
        for (std::size_t i = 0; i < WeaponCount; i++)
        {
            const TriggerProfile& defaults = Weapons[i].Defaults;
            const std::string name = section(Weapons[i]);
            const auto percent = [&](std::string_view key, std::int32_t fallback)
            {
                return static_cast<std::int32_t>(m_Settings.integer(name, key, fallback, 0, 100));
            };
            TriggerProfile& profile = m_Profiles[i];
            profile.Aim = percent("aim", defaults.Aim);
            profile.Fire = percent("fire", defaults.Fire);
            profile.Recoil = percent("recoil", defaults.Recoil);
            profile.Duration = percent("duration", defaults.Duration);
            profile.AimPoint = percent("aim_point", defaults.AimPoint);
            profile.FirePoint = percent("fire_point", defaults.FirePoint);
            profile.AimShape = static_cast<AimMode>(m_Settings.integer(name, "aim_mode", static_cast<std::int64_t>(defaults.AimShape), 0, 3));
            profile.FireShape = static_cast<FireMode>(m_Settings.integer(name, "fire_mode", static_cast<std::int64_t>(defaults.FireShape), 0, 3));
            profile.FollowResistance = m_Settings.flag(name, "follow_resistance", defaults.FollowResistance);
        }
    }

    void TriggerSettings::save(std::size_t weapon)
    {
        const TriggerProfile& profile = m_Profiles[weapon];
        const std::string name = section(Weapons[weapon]);
        m_Settings.setInteger(name, "aim", profile.Aim);
        m_Settings.setInteger(name, "fire", profile.Fire);
        m_Settings.setInteger(name, "recoil", profile.Recoil);
        m_Settings.setInteger(name, "duration", profile.Duration);
        m_Settings.setInteger(name, "aim_point", profile.AimPoint);
        m_Settings.setInteger(name, "fire_point", profile.FirePoint);
        m_Settings.setInteger(name, "aim_mode", static_cast<std::int64_t>(profile.AimShape));
        m_Settings.setInteger(name, "fire_mode", static_cast<std::int64_t>(profile.FireShape));
        m_Settings.setFlag(name, "follow_resistance", profile.FollowResistance);
    }

    void TriggerSettings::reset()
    {
        std::scoped_lock lock(m_Mutex);
        m_CrossBreak = true;
        m_Settings.setFlag(Section, "kick_across_fire_point", true);
        m_Enabled = true;
        m_Settings.setFlag(Section, "enabled", true);
        for (std::size_t i = 0; i < WeaponCount; i++)
        {
            m_Profiles[i] = Weapons[i].Defaults;
            save(i);
        }
    }

    TriggerSettings::Selection TriggerSettings::selection(std::int32_t weapon) const
    {
        std::scoped_lock lock(m_Mutex);
        TriggerProfile profile = weapon >= 0 && static_cast<std::size_t>(weapon) < WeaponCount ? m_Profiles[weapon] : TriggerProfile{};
        profile.CrossBreak = m_CrossBreak;
        return { profile, m_Enabled };
    }

    std::string TriggerSettings::value(Control control, std::int32_t step)
    {
        std::scoped_lock lock(m_Mutex);
        TriggerProfile& profile = m_Profiles[m_Selected];
        const auto toggle = [&](bool& flag)
        {
            if (step != 0)
            {
                flag = !flag;
            }
            return std::string(flag ? "ON" : "OFF");
        };
        const auto percent = [&](std::int32_t& value, std::int32_t increment)
        {
            value = static_cast<std::int32_t>(std::clamp<std::int64_t>(value + std::int64_t(step) * increment, 0, 100));
            return std::format("{}%", value);
        };
        std::string text;
        switch (control)
        {
        case Control::CrossBreak:
            text = toggle(m_CrossBreak);
            m_Settings.setFlag(Section, "kick_across_fire_point", m_CrossBreak);
            break;
        case Control::Enabled:
            text = toggle(m_Enabled);
            m_Settings.setFlag(Section, "enabled", m_Enabled);
            break;
        case Control::Weapon:
            m_Selected = static_cast<std::size_t>(cycle(static_cast<std::int32_t>(m_Selected), step, WeaponCount));
            text = Weapons[m_Selected].Label;
            break;
        case Control::AimMode: {
            constexpr std::string_view Names[] = { "LINEAR", "MIDPOINT DETENT", "CONSTANT", "OFF" };
            const std::int32_t mode = cycle(static_cast<std::int32_t>(profile.AimShape), step, 4);
            profile.AimShape = static_cast<AimMode>(mode);
            text = Names[mode];
            break;
        }
        case Control::FireMode: {
            constexpr std::string_view Names[] = { "KICKBACK", "VIBRATION", "RESISTANCE", "OFF" };
            const std::int32_t mode = cycle(static_cast<std::int32_t>(profile.FireShape), step, 4);
            profile.FireShape = static_cast<FireMode>(mode);
            text = Names[mode];
            break;
        }
        case Control::FollowResistance:
            text = toggle(profile.FollowResistance);
            break;
        case Control::AimPoint:
            text = percent(profile.AimPoint, 1);
            break;
        case Control::FirePoint:
            text = percent(profile.FirePoint, 1);
            break;
        case Control::Aim:
            text = percent(profile.Aim, 5);
            break;
        case Control::Fire:
            text = percent(profile.Fire, 5);
            break;
        case Control::Recoil:
            text = percent(profile.Recoil, 5);
            break;
        case Control::Duration:
            text = percent(profile.Duration, 5);
            break;
        }
        if (step != 0 && control != Control::Weapon && control != Control::Enabled && control != Control::CrossBreak)
        {
            save(m_Selected);
        }
        return text;
    }
}
