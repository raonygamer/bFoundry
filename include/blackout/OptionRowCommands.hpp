#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    enum class RowCommandResult
    {
        Pass,
        Consume,
        Changed
    };

    // Called before Flash handles input, including idle ticks while the focused row is capturing a control.
    struct OptionRowCommands
    {
        RowCommandResult (*Poll)(std::size_t row, bool back);

        RowCommandResult poll(std::size_t row, bool back) const
        {
            return Poll(row, back);
        }

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".commands";
        }

        bool publish(const ModAPI& api, const char* screen) const
        {
            return api.publishService(serviceName(screen).c_str(), this);
        }
    };
}
