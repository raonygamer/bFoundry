#include "InterfaceSettings.hpp"
#include <algorithm>
#include <blackout/SettingAvailability.hpp>
#include <blackout/SettingValues.hpp>
#include <cstdio>

namespace presentation
{
    namespace
    {
        using enum blackout::PreferenceType;
        constexpr blackout::Preference s_Defaults[]{
            { "subtitles", Boolean, 1 }, { "subtitle_background", Boolean, 0 }, { "subtitle_scale", Integer, 100 }, { "subtitle_emphasis", Boolean, 1 }, { "fps_counter", Boolean, 0 }, { "colour_blind", Integer, 0 }, { "menu_animations", Boolean, 1 }, { "pause_on_focus_loss", Boolean, 1 }, { "subtitle_enemies", Boolean, 1 }, { "menu_animation_speed", Integer, 1 }
        };
    }

    std::array<std::atomic<int>, InterfaceSettings::s_Count> InterfaceSettings::s_Values{};
    const blackout::Preferences* InterfaceSettings::s_Preferences{};
    std::mutex InterfaceSettings::s_Mutex;

    bool InterfaceSettings::fpsCounter()
    {
        return s_Values[size_t(Control::FPSCounter)].load() != 0;
    }

    unsigned InterfaceSettings::colourBlind()
    {
        return s_Values[size_t(Control::ColourBlind)].load();
    }

    bool InterfaceSettings::menuAnimations()
    {
        return s_Values[size_t(Control::MenuAnimations)].load() != 0;
    }

    unsigned InterfaceSettings::animationSpeed()
    {
        return s_Values[size_t(Control::AnimationSpeed)].load();
    }

    bool InterfaceSettings::pauseOnFocusLoss()
    {
        return s_Values[size_t(Control::PauseOnFocusLoss)].load() != 0;
    }

    bool InterfaceSettings::enabled()
    {
        return s_Values[size_t(Control::Enabled)].load() != 0;
    }

    bool InterfaceSettings::enemies()
    {
        return s_Values[size_t(Control::Enemies)].load() != 0;
    }

    bool InterfaceSettings::emphasis()
    {
        return s_Values[size_t(Control::Emphasis)].load() != 0;
    }

    bool InterfaceSettings::background()
    {
        return s_Values[size_t(Control::Background)].load() != 0;
    }

    unsigned InterfaceSettings::scale()
    {
        return s_Values[size_t(Control::Scale)].load();
    }

    void InterfaceSettings::load(bool defaults)
    {
        std::lock_guard lock(s_Mutex);
        blackout::Preference values[s_Count];
        static_assert(std::size(s_Defaults) == s_Count);
        std::ranges::copy(s_Defaults, values);
        if (!defaults)
            s_Preferences->read(values);
        values[size_t(Control::Scale)].Value = std::clamp<int64_t>(values[size_t(Control::Scale)].Value, 80, 150);
        values[size_t(Control::ColourBlind)].Value = std::clamp<int64_t>(values[size_t(Control::ColourBlind)].Value, 0, 3);
        values[size_t(Control::AnimationSpeed)].Value = std::clamp<int64_t>(values[size_t(Control::AnimationSpeed)].Value, 1, 5);
        for (size_t i = 0; i < s_Count; ++i) s_Values[i] = static_cast<int>(values[i].Value);
        s_Preferences->write(values);
    }

    void InterfaceSettings::value(int control, int step, char* text, size_t size)
    {
        if (control < 0 || size_t(control) >= s_Count)
            return;
        std::lock_guard lock(s_Mutex);
        auto pref = s_Defaults[control];
        int value = s_Values[control];
        if (step)
        {
            if (control == int(Control::AnimationSpeed) && !menuAnimations())
                step = 0;
            if (control == int(Control::AnimationSpeed))
                value = 1 + (value - 1 + 5 + step % 5) % 5;
            else if (control == int(Control::Scale))
            {
                constexpr int levels = 8;
                auto index = ((value - 80) / 10 + (step % levels) + levels) % levels;
                value = 80 + 10 * index;
            }
            else if (control == int(Control::ColourBlind))
                value = (value + (step % 4) + 4) % 4;
            else
                value = !value;
            s_Values[control] = value;
            pref.Value = value;
            s_Preferences->write(pref);
        }
        if (control == int(Control::AnimationSpeed))
            std::snprintf(text, size, "%dx", value);
        else if (control == int(Control::Scale))
            std::snprintf(text, size, "%d%%", value);
        else if (control == int(Control::ColourBlind))
        {
            static constexpr const char* s_Names[]{ "OFF", "PROTANOPIA", "DEUTERANOPIA", "TRITANOPIA" };
            std::snprintf(text, size, "%s", s_Names[value]);
        }
        else
            std::snprintf(text, size, "%s", value ? "ON" : "OFF");
    }

    const blackout::SettingValues& InterfaceSettings::controls()
    {
        static constexpr blackout::SettingValues s_Settings{ value, []
        {
            load(true);
        } };
        return s_Settings;
    }

    bool InterfaceSettings::publish(const blackout::ModAPI& api)
    {
        const auto lease = api.acquireService(blackout::PreferencesService);
        if (!lease.Interface)
            return false;
        // The host owns the preference store for the entire process.
        s_Preferences = static_cast<const blackout::Preferences*>(lease.Interface);
        load(false);
        api.releaseService(lease);
        static constexpr blackout::SettingAvailability s_Available{ [](int control)
        {
            return control != int(Control::AnimationSpeed) || menuAnimations();
        } };
        return api.publishService(Service, &controls()) && s_Available.publish(api, Service);
    }
}
