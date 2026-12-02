#include "SettingsMenu.hpp"
#include "InterfaceSettings.hpp"
#include <blackout/OptionBranch.hpp>
#include <blackout/RetailOptionRows.hpp>
#include <blackout/SharedOptions.hpp>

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
            { 0, 3, 70, "GENERAL", "blackout-interface/pause_on_focus_loss", blackout::ControlKind::Value, InterfaceSettings::Control::PauseOnFocusLoss, InterfaceSettings::Service },
        };
        static constexpr blackout::SharedOptions s_Display{ "display", "DISPLAY", 0, s_DisplayItems, std::size(s_DisplayItems) };
        static constexpr blackout::SharedOptions s_General{ "general", "GENERAL", 3, s_GeneralItems, std::size(s_GeneralItems) };
        static constexpr blackout::MenuItem s_InterfaceItems[]{
            { 0, 3, 1, "INTERFACE", "blackout-interface/menu_animations", blackout::ControlKind::Value, InterfaceSettings::Control::MenuAnimations, InterfaceSettings::Service },
            { 0, 3, 2, "INTERFACE", "blackout-interface/animation_speed", blackout::ControlKind::Value, InterfaceSettings::Control::AnimationSpeed, InterfaceSettings::Service }
        };
        static constexpr blackout::SharedOptions s_Interface{ "interface", "INTERFACE", 4, s_InterfaceItems, std::size(s_InterfaceItems) };
        static constexpr blackout::OptionBranch s_Text{ "menu.shared.interface", "menu.shared.text", "blackout-truetype/text", 3 };
        static constexpr blackout::RetailOptionRow s_Profile[]{ { nullptr, "Playerprofile_Text", nullptr } };
        static constexpr blackout::RetailOptionRows s_ProfileRows{ s_Profile, 1 };
        return s_General.publish(api, "blackout-interface") && s_Display.publish(api, "blackout-interface") && s_Interface.publish(api, "blackout-interface") && s_Text.publish(api) && api.publishService(blackout::RetailOptionRows::serviceName("OptionsMenuXbox", "menu.shared.general").c_str(), &s_ProfileRows);
    }
}
