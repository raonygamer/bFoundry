#include <foundry/input/dualsense/TriggerSettings.hpp>

#include <foundry/settings/Settings.hpp>

#include <algorithm>
#include <format>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "adaptive_triggers"; ///< Global adaptive trigger preferences.

        /// Names the section storing one profile.
        ///
        /// @param weapon Built-in profile definition.
        /// @return Settings prefix joined with the profile key.
        std::string GetWeaponSection(const Weapon& weapon)
        {
            return std::format("weapon_triggers.{}", weapon.Key);
        }

        /// Wraps a trigger option in either direction.
        ///
        /// @param value Current zero-based index.
        /// @param step Positions to move.
        /// @param count Positive number of choices.
        /// @return Index after the signed step.
        std::int32_t Cycle(std::int32_t value, std::int32_t step, std::int32_t count)
        {
            return (value + count + step % count) % count;
        }
    }

    TriggerSettings::TriggerSettings(Settings& store) :
        settings(store)
    {
        enabled = settings.Flag(Section, "enabled", true);
        crossBreak = settings.Flag(Section, "kick_across_fire_point", true);
        for (std::size_t i = 0; i < WeaponCount; i++)
        {
            const TriggerProfile& defaults = Weapons[i].Defaults;
            const std::string name = GetWeaponSection(Weapons[i]);
            const auto percent = [&](std::string_view key, std::int32_t fallback)
            {
                return static_cast<std::int32_t>(settings.Integer(name, key, fallback, 0, 100));
            };
            TriggerProfile& profile = profiles[i];
            profile.Aim = percent("aim", defaults.Aim);
            profile.Fire = percent("fire", defaults.Fire);
            profile.Recoil = percent("recoil", defaults.Recoil);
            profile.Duration = percent("duration", defaults.Duration);
            profile.AimPoint = percent("aim_point", defaults.AimPoint);
            profile.FirePoint = percent("fire_point", defaults.FirePoint);
            profile.AimShape = static_cast<AimMode>(settings.Integer(name, "aim_mode", static_cast<std::int64_t>(defaults.AimShape), 0, 3));
            profile.FireShape = static_cast<FireMode>(settings.Integer(name, "fire_mode", static_cast<std::int64_t>(defaults.FireShape), 0, 3));
            profile.FollowResistance = settings.Flag(name, "follow_resistance", defaults.FollowResistance);
        }
    }

    void TriggerSettings::Save(std::size_t weapon)
    {
        const TriggerProfile& profile = profiles[weapon];
        const std::string name = GetWeaponSection(Weapons[weapon]);
        settings.SetInteger(name, "aim", profile.Aim);
        settings.SetInteger(name, "fire", profile.Fire);
        settings.SetInteger(name, "recoil", profile.Recoil);
        settings.SetInteger(name, "duration", profile.Duration);
        settings.SetInteger(name, "aim_point", profile.AimPoint);
        settings.SetInteger(name, "fire_point", profile.FirePoint);
        settings.SetInteger(name, "aim_mode", static_cast<std::int64_t>(profile.AimShape));
        settings.SetInteger(name, "fire_mode", static_cast<std::int64_t>(profile.FireShape));
        settings.SetFlag(name, "follow_resistance", profile.FollowResistance);
    }

    void TriggerSettings::Reset()
    {
        std::scoped_lock lock(mutex);
        crossBreak = true;
        settings.SetFlag(Section, "kick_across_fire_point", true);
        enabled = true;
        settings.SetFlag(Section, "enabled", true);
        for (std::size_t i = 0; i < WeaponCount; i++)
        {
            profiles[i] = Weapons[i].Defaults;
            Save(i);
        }
    }

    TriggerSettings::Selection TriggerSettings::GetSelection(std::int32_t weapon) const
    {
        std::scoped_lock lock(mutex);
        TriggerProfile profile = weapon >= 0 && static_cast<std::size_t>(weapon) < WeaponCount ? profiles[weapon] : TriggerProfile{};
        profile.CrossBreak = crossBreak;
        return { profile, enabled };
    }

    std::string TriggerSettings::Value(Control control, std::int32_t step)
    {
        std::scoped_lock lock(mutex);
        TriggerProfile& profile = profiles[selected];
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
            text = toggle(crossBreak);
            settings.SetFlag(Section, "kick_across_fire_point", crossBreak);
            break;
        case Control::Enabled:
            text = toggle(enabled);
            settings.SetFlag(Section, "enabled", enabled);
            break;
        case Control::Weapon:
            selected = static_cast<std::size_t>(Cycle(static_cast<std::int32_t>(selected), step, WeaponCount));
            text = Weapons[selected].Label;
            break;
        case Control::AimMode: {
            constexpr std::string_view Names[] = { "LINEAR", "MIDPOINT DETENT", "CONSTANT", "OFF" };
            const std::int32_t mode = Cycle(static_cast<std::int32_t>(profile.AimShape), step, 4);
            profile.AimShape = static_cast<AimMode>(mode);
            text = Names[mode];
            break;
        }
        case Control::FireMode: {
            constexpr std::string_view Names[] = { "KICKBACK", "VIBRATION", "RESISTANCE", "OFF" };
            const std::int32_t mode = Cycle(static_cast<std::int32_t>(profile.FireShape), step, 4);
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
            Save(selected);
        }
        return text;
    }
}
