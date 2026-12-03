#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // Optional companion to a SettingValues provider, for rows that Confirm runs and left and right leave alone, such
    // as buttons and status lines. Their values come from the provider with a step of 0.
    struct SettingActions
    {
        bool (*IsAction)(int control);
        // false when nothing happened, such as for a status line
        bool (*Run)(int control);

        bool isAction(int control) const
        {
            return IsAction(control);
        }

        bool run(int control) const
        {
            return Run(control);
        }

        static std::string serviceName(const char* provider)
        {
            return std::string(provider) + ".actions";
        }

        bool publish(const ModAPI& api, const char* provider) const
        {
            return api.publishService(serviceName(provider).c_str(), this);
        }
    };
}
