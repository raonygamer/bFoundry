#include "TextSettings.hpp"
#include "truetype/retail/FontBinding.hpp"
#include <algorithm>
#include <array>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingAvailability.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SharedOptions.hpp>
#include <cstdio>

namespace fonts
{
    namespace
    {
        constexpr char s_Service[] = "truetype.settings.1";
        using enum blackout::PreferenceType;
        constexpr std::array s_Defaults{
            blackout::Preference{ "scalable_fonts", Boolean, 1 },
            blackout::Preference{ "font_aa_strength", Integer, 0 },
            blackout::Preference{ "font_glyph_spacing", Boolean, 1 },
            blackout::Preference{ "reconstruct_scalable_fonts", Boolean, 0 }
        };
        constexpr int s_AAStep = 25, s_MaxAA = 200;
    }

    TextSettings TextSettings::s_Instance;

    bool TextSettings::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::Preferences> preferences(api, blackout::PreferencesService);
        if (!preferences)
            return false;
        auto saved = s_Defaults;
        // Preserve the previous bitmap replacement toggle when upgrading an installation.
        blackout::Preference previous{ "font_reconstruction", Boolean, saved[0].Value };
        preferences->read({ &previous, 1 });
        saved[0].Value = previous.Value;
        preferences->read(saved);
        auto& self = s_Instance;
        self.m_API = &api;
        self.m_ScalableFonts = saved[0].Value != 0;
        const auto percent = std::clamp<std::int64_t>(saved[1].Value, 0, s_MaxAA);
        self.m_AA = static_cast<int>((percent + s_AAStep / 2) / s_AAStep * s_AAStep);
        self.m_Spacing = saved[2].Value != 0;
        self.m_Reconstruct = saved[3].Value != 0;
        self.apply();

        static constexpr blackout::MenuItem s_Rows[]{
            { 0, 6, 0, "TEXT", "blackout-truetype/scalable_fonts", blackout::ControlKind::Value, Control::ScalableFonts, s_Service },
            { 0, 6, 1, "TEXT", "blackout-truetype/font_source", blackout::ControlKind::Value, Control::FontSource, s_Service },
            { 0, 6, 2, "TEXT", "blackout-truetype/aa_strength", blackout::ControlKind::Value, Control::AAStrength, s_Service },
            { 0, 6, 3, "TEXT", "blackout-truetype/glyph_spacing", blackout::ControlKind::Value, Control::GlyphSpacing, s_Service }
        };
        static constexpr blackout::SharedOptions s_Text{ "text", "TEXT", 6, s_Rows, std::size(s_Rows) };
        static constexpr blackout::SettingValues s_Values{ value, reset };
        static constexpr blackout::SettingAvailability s_Availability{ enabled };
        return api.publishService(s_Service, &s_Values) && s_Availability.publish(api, s_Service) && s_Text.publish(api, "blackout-truetype");
    }

    bool TextSettings::enabled(int control)
    {
        const auto& binding = retail::FontBinding::instance();
        switch (static_cast<Control>(control))
        {
        case Control::ScalableFonts:
            return binding.available();
        case Control::AAStrength:
            return s_Instance.m_ScalableFonts && binding.adjustableAA();
        case Control::FontSource:
        case Control::GlyphSpacing:
            return s_Instance.m_ScalableFonts && binding.available();
        }
        return false;
    }

    void TextSettings::apply() const
    {
        auto& binding = retail::FontBinding::instance();
        binding.setOrigin(m_Reconstruct ? retail::FontOrigin::Reconstructed : retail::FontOrigin::File);
        binding.setAAStrength(m_AA);
        binding.setGlyphSpacing(m_Spacing);
        binding.setScalableFonts(m_ScalableFonts);
    }

    void TextSettings::save() const
    {
        blackout::ServiceRef<blackout::Preferences> preferences(*m_API, blackout::PreferencesService);
        if (preferences)
        {
            auto values = s_Defaults;
            values[0].Value = m_ScalableFonts;
            values[1].Value = m_AA;
            values[2].Value = m_Spacing;
            values[3].Value = m_Reconstruct;
            preferences->write(values);
        }
    }

    void TextSettings::value(int control, int step, char* text, std::size_t size)
    {
        if (!text || !size)
            return;
        auto& self = s_Instance;
        const bool change = step && enabled(control);
        switch (static_cast<Control>(control))
        {
        case Control::ScalableFonts:
            if (change)
                self.m_ScalableFonts = !self.m_ScalableFonts;
            std::snprintf(text, size, "%s", !retail::FontBinding::instance().available() ? "blackout-i18n/not_supported" : self.m_ScalableFonts ? "ON"
                                                                                                                                                : "OFF");
            break;
        case Control::AAStrength:
            if (change)
            {
                constexpr int count = s_MaxAA / s_AAStep + 1;
                self.m_AA = ((self.m_AA / s_AAStep + step % count + count) % count) * s_AAStep;
            }
            std::snprintf(text, size, "%d%%", self.m_AA);
            break;
        case Control::FontSource:
            if (change)
                self.m_Reconstruct = !self.m_Reconstruct;
            std::snprintf(text, size, "%s", self.m_Reconstruct ? "blackout-truetype/reconstructed" : "TRUETYPE");
            break;
        case Control::GlyphSpacing:
            if (change)
                self.m_Spacing = !self.m_Spacing;
            std::snprintf(text, size, "%s", self.m_Spacing ? "ON" : "OFF");
            break;
        default:
            return;
        }
        if (change)
        {
            self.apply();
            self.save();
        }
    }

    void TextSettings::reset()
    {
        auto& self = s_Instance;
        self.m_ScalableFonts = s_Defaults[0].Value != 0;
        self.m_AA = static_cast<int>(s_Defaults[1].Value);
        self.m_Spacing = s_Defaults[2].Value != 0;
        self.m_Reconstruct = s_Defaults[3].Value != 0;
        self.apply();
        self.save();
    }
}
