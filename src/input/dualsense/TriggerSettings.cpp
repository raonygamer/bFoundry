#include "TriggerSettings.hpp"
#include <algorithm>
#include <blackout/ServiceRef.hpp>
#include <cstdio>

namespace input
{
    namespace
    {
        using enum blackout::PreferenceType;
        constexpr int s_OriginalPoints[]{ 30, 55, 45, 25, 35, 42, 65, 50, 24, 28, 50, 52, 35, 58, 28, 30, 38 };
        static_assert(std::size(s_OriginalPoints) == WeaponCount);

        auto profileFields(const TriggerProfile& p)
        {
            return std::to_array<blackout::Preference>({ { "aim", Integer, p.Aim }, { "fire", Integer, p.Fire }, { "recoil", Integer, p.Recoil }, { "duration", Integer, p.Duration }, { "aim_point", Integer, p.AimPoint }, { "fire_point", Integer, p.FirePoint }, { "aim_mode", Integer, int(p.AimShape) }, { "fire_mode", Integer, int(p.FireShape) }, { "follow_resistance", Boolean, p.FollowResistance } });
        }

        int cycle(int value, int step, int count)
        {
            return (value + count + step % count) % count;
        }
    }

    TriggerSettings TriggerSettings::s_Instance;

    void TriggerSettings::load()
    {
        blackout::Preference root[]{ { "adaptive_triggers", Boolean, 1 }, { "weapon_trigger_revision", Integer, 0 }, { "kick_across_fire_point", Boolean, 1 } };
        m_Root->read(root);
        m_Enabled = root[0].Value != 0;
        m_CrossBreak = root[2].Value != 0;
        for (std::size_t i = 0; i < WeaponCount; ++i)
        {
            const auto& weapon = Weapons[i];
            const char* path[]{ "weapon_triggers", weapon.Key };
            auto fields = profileFields(weapon.Defaults);
            m_Tables->read(path, fields);
            auto number = [&](int index, int max = 100)
            {
                return int(std::clamp<std::int64_t>(fields[index].Value, 0, max));
            };
            int firePoint = number(5);
            if (root[1].Value < 1 && firePoint == s_OriginalPoints[i])
                firePoint = weapon.Defaults.FirePoint;
            m_Profiles[i] = { number(0), number(1), number(2), number(3), number(4), firePoint, AimMode(number(6, 3)), FireMode(number(7, 3)), fields[8].Value != 0 };
            save(i);
        }
        if (root[1].Value < 1)
            root[1].Value = 1;
        m_Root->write(root);
    }

    void TriggerSettings::save(std::size_t weapon) const
    {
        const char* path[]{ "weapon_triggers", Weapons[weapon].Key };
        m_Tables->write(path, profileFields(m_Profiles[weapon]));
    }

    void TriggerSettings::reset()
    {
        std::lock_guard lock(m_Mutex);
        m_CrossBreak = true;
        m_Root->write({ "kick_across_fire_point", Boolean, 1 });
        m_Enabled = true;
        m_Root->write({ "adaptive_triggers", Boolean, 1 });
        for (std::size_t i = 0; i < WeaponCount; ++i)
        {
            m_Profiles[i] = Weapons[i].Defaults;
            save(i);
        }
    }

    TriggerSettings::Selection TriggerSettings::selection(int weapon)
    {
        auto& self = s_Instance;
        std::lock_guard lock(self.m_Mutex);
        auto profile = static_cast<unsigned>(weapon) < WeaponCount ? self.m_Profiles[weapon] : TriggerProfile{};
        profile.CrossBreak = self.m_CrossBreak;
        return { profile, self.m_Enabled };
    }

    void TriggerSettings::value(Control control, int step, char* text, std::size_t size)
    {
        if (!text || !size)
            return;
        std::lock_guard lock(m_Mutex);
        auto& profile = m_Profiles[m_Selected];
        const char* label = nullptr;
        auto percent = [&](int& value, int increment)
        {
            value = int(std::clamp<std::int64_t>(value + std::int64_t(step) * increment, 0, 100));
            std::snprintf(text, size, "%d%%", value);
        };
        using enum Control;
        switch (control)
        {
        case CrossBreak:
            if (step)
            {
                m_CrossBreak = !m_CrossBreak;
                m_Root->write({ "kick_across_fire_point", Boolean, m_CrossBreak });
            }
            label = m_CrossBreak ? "ON" : "OFF";
            break;
        case Enabled:
            if (step)
            {
                m_Enabled = !m_Enabled;
                m_Root->write({ "adaptive_triggers", Boolean, m_Enabled });
            }
            label = m_Enabled ? "ON" : "OFF";
            break;
        case Weapon:
            m_Selected = cycle(m_Selected, step, WeaponCount);
            label = Weapons[m_Selected].Label;
            break;
        case AimMode: {
            constexpr const char* names[]{ "LINEAR", "MIDPOINT DETENT", "CONSTANT", "OFF" };
            int mode = cycle(int(profile.AimShape), step, 4);
            profile.AimShape = input::AimMode(mode);
            label = names[mode];
            break;
        }
        case FireMode: {
            constexpr const char* names[]{ "KICKBACK", "VIBRATION", "RESISTANCE", "OFF" };
            int mode = cycle(int(profile.FireShape), step, 4);
            profile.FireShape = input::FireMode(mode);
            label = names[mode];
            break;
        }
        case FollowResistance:
            if (step)
                profile.FollowResistance = !profile.FollowResistance;
            label = profile.FollowResistance ? "ON" : "OFF";
            break;
        case AimPoint:
            percent(profile.AimPoint, 1);
            break;
        case FirePoint:
            percent(profile.FirePoint, 1);
            break;
        case Aim:
            percent(profile.Aim, 5);
            break;
        case Fire:
            percent(profile.Fire, 5);
            break;
        case Recoil:
            percent(profile.Recoil, 5);
            break;
        case Duration:
            percent(profile.Duration, 5);
            break;
        default:
            text[0] = 0;
            return;
        }
        if (label)
            std::snprintf(text, size, "%s", label);
        if (step && control != Weapon && control != Enabled && control != CrossBreak)
            save(m_Selected);
    }

    const blackout::SettingValues& TriggerSettings::controls()
    {
        static constexpr blackout::SettingValues s_Controls{ [](int control, int step, char* text, std::size_t size)
        {
            s_Instance.value(static_cast<Control>(control), step, text, size);
        }, []
        {
            s_Instance.reset();
        } };
        return s_Controls;
    }

    bool TriggerSettings::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::Preferences> root(api, blackout::PreferencesService);
        blackout::ServiceRef<blackout::PreferenceTables> tables(api, blackout::PreferenceTablesService);
        if (!root || !tables)
            return false;
        s_Instance.m_Root = &*root;
        s_Instance.m_Tables = &*tables;
        s_Instance.load();
        return api.publishService(Service, &controls());
    }
}
