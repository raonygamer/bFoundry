#include "SettingsMenu.hpp"
#include <blackout/MenuItem.hpp>
#include <blackout/PresentationServices.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SharedOptions.hpp>
#include <cstdio>
#include <string_view>

namespace cinematics
{
    const blackout::Preferences* SettingsMenu::s_Preferences{};
    std::atomic<bool> SettingsMenu::s_SkipIntros{};
    std::atomic<bool> SettingsMenu::s_FillFrame{ true };

    namespace
    {
        constexpr char s_SkipKey[] = "skip_intros";
        constexpr char s_ScaleKey[] = "fmv_scale";
    }

    bool SettingsMenu::skip(const char* name, std::size_t length)
    {
        const std::string_view movie(name, length);
        return s_SkipIntros.load() && (movie.starts_with("LO_") || movie.starts_with("02_"));
    }

    float SettingsMenu::frameScale(float nativeWidth, float& verticalScale)
    {
        if (!s_FillFrame.load())
            return nativeWidth;
        verticalScale = 1.f / nativeWidth;
        return 1.f;
    }

    void SettingsMenu::value(int control, int step, char* text, std::size_t size)
    {
        switch (static_cast<Control>(control))
        {
        case Control::FMVScale: {
            const bool fill = s_FillFrame.load() != bool(step);
            if (step)
            {
                s_FillFrame = fill;
                s_Preferences->write({ s_ScaleKey, blackout::PreferenceType::Integer, fill ? 0 : 1 });
            }
            std::snprintf(text, size, "%s", fill ? "FILL" : "4:3");
            break;
        }
        case Control::SkipIntros: {
            const bool skip = s_SkipIntros.load() != bool(step);
            if (step)
            {
                s_SkipIntros = skip;
                s_Preferences->write({ s_SkipKey, blackout::PreferenceType::Boolean, skip });
            }
            std::snprintf(text, size, "%s", skip ? "ON" : "OFF");
            break;
        }
        }
    }

    void SettingsMenu::reset()
    {
        s_SkipIntros = false;
        s_FillFrame = true;
        const blackout::Preference defaults[]{
            { s_SkipKey, blackout::PreferenceType::Boolean, 0 },
            { s_ScaleKey, blackout::PreferenceType::Integer, 0 },
        };
        s_Preferences->write(defaults);
    }

    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        const auto lease = api.acquireService(blackout::PreferencesService);
        if (!lease.Interface)
            return false;
        s_Preferences = static_cast<const blackout::Preferences*>(lease.Interface);
        blackout::Preference saved[]{
            { s_SkipKey, blackout::PreferenceType::Boolean, 0 },
            { s_ScaleKey, blackout::PreferenceType::Integer, 0 },
        };
        s_Preferences->read(saved);
        api.releaseService(lease);
        s_SkipIntros = saved[0].Value != 0;
        s_FillFrame = saved[1].Value == 0;

        static constexpr char s_ValuesService[] = "cinematics.settings.1";
        static constexpr blackout::MenuItem s_DisplayItems[]{
            { 0, 0, 15, "DISPLAY", "blackout-cinematics/fmv_scale", blackout::ControlKind::Value, Control::FMVScale, s_ValuesService },
        };
        static constexpr blackout::MenuItem s_GeneralItems[]{
            { 0, 3, 68, "GENERAL", "blackout-cinematics/skip_intros", blackout::ControlKind::Value, Control::SkipIntros, s_ValuesService },
        };
        static constexpr blackout::SharedOptions s_Display{ "display", "DISPLAY", 0, s_DisplayItems, std::size(s_DisplayItems) };
        static constexpr blackout::SharedOptions s_General{ "general", "GENERAL", 3, s_GeneralItems, std::size(s_GeneralItems) };

        static constexpr blackout::SettingValues s_Values{ value, reset };
        static constexpr mods::MoviePresentation s_Presentation{ skip, frameScale };
        return s_General.publish(api, "blackout-cinematics") && s_Display.publish(api, "blackout-cinematics") && api.publishService(s_ValuesService, &s_Values) &&
               api.publishService(mods::MoviePresentationService, &s_Presentation);
    }
}
