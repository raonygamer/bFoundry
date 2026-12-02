#pragma once
#include "TriggerProfile.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/PreferenceTables.hpp>
#include <blackout/SettingValues.hpp>
#include <mutex>

namespace input
{
    class TriggerSettings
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
            bool Effects;
        };

        static constexpr char Service[] = "input.trigger.settings.1";
        static bool publish(const blackout::ModAPI& api);
        static const blackout::SettingValues& controls();
        static Selection selection(int weapon);

    private:
        static TriggerSettings s_Instance;
        std::mutex m_Mutex;
        const blackout::Preferences* m_Root{};
        const blackout::PreferenceTables* m_Tables{};
        std::array<TriggerProfile, WeaponCount> m_Profiles{};
        int m_Selected{};
        bool m_Enabled{ true }, m_CrossBreak{ true };
        void load();
        void save(std::size_t weapon) const;
        void reset();
        void value(Control control, int step, char* text, std::size_t size);
    };
}
