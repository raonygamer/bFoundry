#include "DisplayMenu.hpp"
#include "DisplaySettings.hpp"
#include <blackout/SharedOptions.hpp>
namespace display
{
    bool DisplayMenu::publish(const blackout::ModAPI& api)
    {
        using enum DisplaySettings::Control;
        using enum blackout::ControlKind;
        constexpr auto provider = DisplaySettings::Service;
        static constexpr blackout::MenuItem items[]{
            { 0, 0, 1, "DISPLAY", "MONITOR", Value, Monitor, provider }, { 0, 0, 2, "DISPLAY", "DISPLAY MODE", Value, Mode, provider }, { 0, 0, 3, "DISPLAY", "RESOLUTION", Value, Output, provider }, { 0, 0, 4, "DISPLAY", "RENDER RESOLUTION", Value, Render, provider }, { 0, 0, 9, "DISPLAY", "FIELD OF VIEW", Value, WorldFOV, provider }, { 0, 0, 10, "DISPLAY", "VIEWMODEL FIELD OF VIEW", Value, ModelFOV, provider }, { 0, 0, 11, "DISPLAY", "VERTICAL SYNC", Value, VSync, provider }, { 0, 0, 12, "DISPLAY", "HDR OUTPUT", Value, HDR, provider }, { 0, 0, 13, "DISPLAY", "MAX FRAME RATE", Value, Limit, provider }, { 0, 0, 19, "DISPLAY", "APPLY", Value, Apply, provider }
        };
        static constexpr blackout::SharedOptions category{ "display", "DISPLAY", 0, items, std::size(items), DisplaySettings::begin };

        return DisplaySettings::publish(api) && category.publish(api, "blackout-display");
    }
}
