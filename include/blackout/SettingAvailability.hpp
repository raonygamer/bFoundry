#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // Optional companion to a SettingValues provider. Unavailable controls remain visible.
    struct SettingAvailability
    {
        bool (*Enabled)(int control);

        bool enabled(int control) const
        {
            return Enabled(control);
        }

        static std::string serviceName(const char* provider)
        {
            return std::string(provider) + ".availability";
        }

        bool publish(const ModAPI& api, const char* provider) const
        {
            return api.publishService(serviceName(provider).c_str(), this);
        }
    };
}
