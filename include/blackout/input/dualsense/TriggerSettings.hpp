#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>

#include <mutex>
#include <string>

namespace blackout
{
    class Settings;
}

namespace blackout::input
{
    // The adaptive triggers' settings, in the settings' "adaptive_triggers" section, and
    // each weapon's profile in a "weapon_triggers.<weapon>" section. Read on any thread;
    // changed by the options menu, one weapon at a time, the one selected.
    class BLACKOUT_API TriggerSettings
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

        explicit TriggerSettings(Settings& settings);

        // The profile of the weapon, by the game's number, or none.
        Selection selection(std::int32_t weapon) const;

        // Steps the control step times and returns it as the menu shows it.
        std::string value(Control control, std::int32_t step);
        void reset();

    private:
        void save(std::size_t weapon);

        Settings& m_Settings;
        mutable std::mutex m_Mutex;
        std::array<TriggerProfile, WeaponCount> m_Profiles = {};
        std::size_t m_Selected = 0;
        bool m_Enabled = true;
        bool m_CrossBreak = true;
    };
}
