#include "SettingsMenu.hpp"
#include "InterfaceSettings.hpp"
#include <blackout/OptionsEntry.hpp>
#include <blackout/SharedOptions.hpp>
#include <blackout/ValueScreen.hpp>

namespace presentation
{
    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        if (!InterfaceSettings::publish(api))
            return false;
        static constexpr blackout::MenuItem s_DisplayItems[]{
            { 0, 0, 14, "DISPLAY", "blackout-interface/fps_counter", blackout::ControlKind::Value, InterfaceSettings::Control::FPSCounter, InterfaceSettings::Service },
            { 0, 0, 16, "DISPLAY", "blackout-interface/colour_blind_mode", blackout::ControlKind::Value, InterfaceSettings::Control::ColourBlind, InterfaceSettings::Service },
        };
        static constexpr blackout::MenuItem s_GeneralItems[]{
            { 0, 3, 69, "GENERAL", "blackout-interface/menu_animations", blackout::ControlKind::Value, InterfaceSettings::Control::MenuAnimations, InterfaceSettings::Service },
            { 0, 3, 70, "GENERAL", "blackout-interface/pause_on_focus_loss", blackout::ControlKind::Value, InterfaceSettings::Control::PauseOnFocusLoss, InterfaceSettings::Service },
        };
        static constexpr blackout::MenuItem s_Subtitles[]{
            { 0, 4, 74, "SUBTITLES", "blackout-interface/show_subtitles", blackout::ControlKind::Value, InterfaceSettings::Control::Enabled, InterfaceSettings::Service },
            { 0, 4, 75, "SUBTITLES", "blackout-interface/subtitle_background", blackout::ControlKind::Value, InterfaceSettings::Control::Background, InterfaceSettings::Service },
            { 0, 4, 76, "SUBTITLES", "blackout-interface/text_size", blackout::ControlKind::Value, InterfaceSettings::Control::Scale, InterfaceSettings::Service },
            { 0, 4, 77, "SUBTITLES", "blackout-interface/emphasize_current_word", blackout::ControlKind::Value, InterfaceSettings::Control::Emphasis, InterfaceSettings::Service },
            { 0, 4, 78, "SUBTITLES", "blackout-interface/enemy_subtitles", blackout::ControlKind::Value, InterfaceSettings::Control::Enemies, InterfaceSettings::Service },
        };
        static constexpr blackout::SharedOptions s_Display{ "display", "DISPLAY", 0, s_DisplayItems, std::size(s_DisplayItems) };
        static constexpr blackout::SharedOptions s_General{ "general", "GENERAL", 3, s_GeneralItems, std::size(s_GeneralItems) };
        static constexpr blackout::OptionsEntry s_SubtitleEntry{ "SUBTITLES", "interface.screen.subtitles.1", 5 };
        return s_General.publish(api, "blackout-interface") && s_Display.publish(api, "blackout-interface") && blackout::ValueScreen<s_Subtitles>::publish(api, "interface.screen.subtitles.1", InterfaceSettings::controls()) && api.publishService("menu.options.entry.subtitles", &s_SubtitleEntry);
    }
}
