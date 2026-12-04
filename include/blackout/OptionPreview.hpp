#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // In the pause menu, the GRAPHICS screen of DISPLAY and the pages under it widen the opening beside the menu into a
    // window on the paused game's world. A page publishes this to keep the opening as it is:
    //     static constexpr blackout::OptionPreview s_Preview{ false };
    //     s_Preview.publish(*api, "menu.shared.my-page");
    struct OptionPreview
    {
        bool Shown;

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".preview";
        }

        // the table needs static storage
        bool publish(const ModAPI& api, const char* screen) const
        {
            return api.publishService(serviceName(screen).c_str(), this);
        }
    };
}
