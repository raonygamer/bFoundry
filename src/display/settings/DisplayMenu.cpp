#include "DisplayMenu.hpp"
#include "../camera/CameraLens.hpp"
#include "DisplaySettings.hpp"
#include "i18n/game/RetailText.hpp"
#include <algorithm>
#include <blackout/OptionBranch.hpp>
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
        static constexpr blackout::MenuItem s_MonitorRows[]{
            { 0, 0, 1, "MONITOR", "blackout-display/monitor", Value, Monitor, provider },
            { 0, 0, 2, "MONITOR", "blackout-display/display_mode", Value, Mode, provider },
            { 0, 0, 3, "MONITOR", "blackout-display/resolution", Value, Output, provider },
            { 0, 0, 4, "MONITOR", "blackout-display/render_resolution", Value, Render, provider },
            { 0, 0, 11, "MONITOR", "blackout-display/vertical_sync", Value, VSync, provider },
            { 0, 0, 12, "MONITOR", "blackout-display/hdr_output", Value, HDR, provider },
            { 0, 0, 13, "MONITOR", "blackout-display/max_frame_rate", Value, Limit, provider },
            { 0, 0, 14, "MONITOR", "blackout-display/brightness", Value, Brightness, provider }
        };
        static constexpr blackout::SharedOptions s_Monitor{ blackout::MonitorCategory.ID, blackout::MonitorCategory.Title, blackout::MonitorCategory.Order, s_MonitorRows, std::size(s_MonitorRows), DisplaySettings::begin };
        static constexpr blackout::MenuItem s_CameraRows[]{
            { 0, 0, 9, "CAMERA", "blackout-display/field_of_view", Value, WorldFOV, provider },
            { 0, 0, 10, "CAMERA", "blackout-display/viewmodel_field_of_view", Value, ModelFOV, provider }
        };
        static constexpr blackout::SharedOptions s_Camera{ "camera", "CAMERA", 0, s_CameraRows, std::size(s_CameraRows) };
        static constexpr blackout::OptionActions s_CameraActions{
            [](blackout::OptionCommand command) -> const char*
        {
            return command == blackout::OptionCommand::Defaults ? "blackout-display/defaults" : nullptr;
        },
            [](blackout::OptionCommand command)
        {
            return command == blackout::OptionCommand::Defaults;
        },
            [](blackout::OptionCommand command)
        {
            if (command != blackout::OptionCommand::Defaults)
                return false;
            CameraLens::controls().reset();
            return true;
        }
        };
        static constexpr blackout::OptionBranch s_Branches[]{
            { "menu.shared.display", blackout::MonitorCategory.Screen, "blackout-display/monitor", 0 },
            { "menu.shared.display", "menu.shared.camera", "blackout-display/camera", 1 },
            { "menu.shared.display", blackout::GraphicsCategory.Screen, blackout::GraphicsCategory.Title, 2 }
        };
        static constexpr blackout::SetupCategory s_Picture{ "menu.shared.display", "blackout-display/picture_setup" };
        return DisplaySettings::publish(api) && DisplaySettings::actions().publish(api, "menu.shared.monitor") && s_CameraActions.publish(api, "menu.shared.camera") && s_Monitor.publish(api, "blackout-display") && s_Camera.publish(api, "blackout-display") && std::ranges::all_of(s_Branches, [&](const auto& branch)
        {
            return branch.publish(api);
        }) && api.publishService(blackout::PictureSetupCategory, &s_Picture);
    }
}
