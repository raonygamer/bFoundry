#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // Optional companion to a SettingValues provider: a bar in place of a row's value while something is under way.
    struct SettingProgress
    {
        // 0 to 1, negative for a row without a bar. Asked every frame the row shows
        float (*Progress)(int control);

        float progress(int control) const
        {
            return Progress(control);
        }

        static std::string serviceName(const char* provider)
        {
            return std::string(provider) + ".progress";
        }

        bool publish(const ModAPI& api, const char* provider) const
        {
            return api.publishService(serviceName(provider).c_str(), this);
        }
    };
}
