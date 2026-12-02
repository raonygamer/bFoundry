#include "DisplayMenu.hpp"
#include "DisplaySettings.hpp"
#include "i18n/game/RetailText.hpp"
#include <blackout/SetupOptions.hpp>
#include <blackout/SharedOptions.hpp>

namespace display
{
    bool DisplayMenu::publish(const blackout::ModAPI& api)
    {
        constexpr std::uint32_t displaySetupID = 0xD1F0D39A;
        if (!localization::RetailText::instance().bind(displaySetupID, "blackout-display/picture_setup"))
            return false;
        using enum DisplaySettings::Control;
        using enum blackout::ControlKind;
        constexpr auto provider = DisplaySettings::Service;
        static constexpr blackout::MenuItem s_Items[]{
            { 0, 0, 1, "DISPLAY", "blackout-display/monitor", Value, Monitor, provider }, { 0, 0, 2, "DISPLAY", "blackout-display/display_mode", Value, Mode, provider }, { 0, 0, 3, "DISPLAY", "blackout-display/resolution", Value, Output, provider }, { 0, 0, 4, "DISPLAY", "blackout-display/render_resolution", Value, Render, provider }, { 0, 0, 9, "DISPLAY", "blackout-display/field_of_view", Value, WorldFOV, provider }, { 0, 0, 10, "DISPLAY", "blackout-display/viewmodel_field_of_view", Value, ModelFOV, provider }, { 0, 0, 11, "DISPLAY", "blackout-display/vertical_sync", Value, VSync, provider }, { 0, 0, 12, "DISPLAY", "blackout-display/hdr_output", Value, HDR, provider }, { 0, 0, 13, "DISPLAY", "blackout-display/max_frame_rate", Value, Limit, provider }
        };
        static constexpr blackout::SharedOptions s_Category{ "display", "DISPLAY", 0, s_Items, std::size(s_Items), DisplaySettings::begin };

        static constexpr blackout::SetupCategory s_Picture{ "menu.shared.display", "blackout-display/picture_setup" };
        return DisplaySettings::publish(api) && DisplaySettings::actions().publish(api, s_Picture.Screen) && s_Category.publish(api, "blackout-display") && api.publishService(blackout::PictureSetupCategory, &s_Picture);
    }
}
