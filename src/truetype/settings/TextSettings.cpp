#include "TextSettings.hpp"
#include "truetype/retail/FontBinding.hpp"
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SharedOptions.hpp>
#include <cstdio>

namespace fonts
{
    namespace
    {
        constexpr char s_Key[] = "font_reconstruction";
        constexpr char s_Service[] = "truetype.settings.1";
        constexpr blackout::Preference s_Default{ s_Key, blackout::PreferenceType::Boolean, 1 };
        enum class Control
        {
            Reconstruction
        };
    }

    const blackout::ModAPI* TextSettings::s_API{};

    bool TextSettings::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::Preferences> preferences(api, blackout::PreferencesService);
        if (!preferences)
            return false;
        auto saved = s_Default;
        preferences->read({ &saved, 1 });
        retail::FontBinding::instance().setReconstruction(saved.Value != 0);
        s_API = &api;

        static constexpr blackout::MenuItem s_Rows[]{
            { 0, 6, 0, "TEXT", "blackout-truetype/font_reconstruction", blackout::ControlKind::Value, Control::Reconstruction, s_Service },
        };
        static constexpr blackout::SharedOptions s_Text{ "text", "TEXT", 6, s_Rows, std::size(s_Rows) };
        static constexpr blackout::SettingValues s_Values{ value, reset };
        return api.publishService(s_Service, &s_Values) && s_Text.publish(api, "blackout-truetype");
    }

    void TextSettings::setReconstruction(bool enabled)
    {
        blackout::ServiceRef<blackout::Preferences> preferences(*s_API, blackout::PreferencesService);
        if (preferences)
        {
            preferences->write({ s_Key, blackout::PreferenceType::Boolean, enabled });
            retail::FontBinding::instance().setReconstruction(enabled);
        }
    }

    void TextSettings::value(int control, int step, char* text, std::size_t size)
    {
        if (control != static_cast<int>(Control::Reconstruction) || !text || !size)
            return;
        const auto& binding = retail::FontBinding::instance();
        if (step && binding.available())
            setReconstruction(!binding.reconstructionEnabled());
        const char* value = "blackout-i18n/not_supported";
        if (binding.available())
            value = binding.reconstructionEnabled() ? "ON" : "OFF";
        std::snprintf(text, size, "%s", value);
    }

    void TextSettings::reset()
    {
        if (retail::FontBinding::instance().available())
            setReconstruction(s_Default.Value != 0);
    }
}
