#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

#include <mutex>
#include <string>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    // The adaptive triggers' settings, in the settings' "adaptive_triggers" section, and
    // each weapon's profile in a "weapon_triggers.<weapon>" section. Read on any thread;
    // changed by the options menu, one weapon at a time, the one selected.
    class FOUNDRY_API TriggerSettings
    {
    public:
        enum class Control
        {
            Enabled,
            Weapon,
            AimMode,
            FireMode,
            AimPoint,
            FirePoint,
            FollowResistance,
            Aim,
            Fire,
            Recoil,
            Duration,
            CrossBreak
        };

        struct Selection
        {
            TriggerProfile Profile;
            bool Effects = false;
        };

        explicit TriggerSettings(Settings& store);

        // The profile of the weapon, by the game's number, or none.
        Selection GetSelection(std::int32_t weapon) const;

        // Steps the control step times and returns it as the menu shows it.
        std::string Value(Control control, std::int32_t step);
        void Reset();

    private:
        void Save(std::size_t weapon);

        Settings& settings;
        mutable std::mutex mutex;
        std::array<TriggerProfile, WeaponCount> profiles = {};
        std::size_t selected = 0;
        bool enabled = true;
        bool crossBreak = true;
    };
}
