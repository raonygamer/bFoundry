#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    enum class OptionCommand
    {
        Apply,
        Defaults
    };

    struct OptionActions
    {
        const char* (*Label)(OptionCommand);
        bool (*Enabled)(OptionCommand);
        bool (*Invoke)(OptionCommand);

        const char* label(OptionCommand command) const
        {
            return Label(command);
        }

        bool enabled(OptionCommand command) const
        {
            return Enabled(command);
        }

        bool invoke(OptionCommand command) const
        {
            return Invoke(command);
        }

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".actions";
        }

        bool publish(const ModAPI& api, const char* screen) const
        {
            return api.publishService(serviceName(screen).c_str(), this);
        }
    };
}
