#pragma once

#include "Runner.hpp"

#include <format>
#include <utility>

namespace blackout
{
    // Writes a line to bRunner's log.
    template <typename... Arguments>
    void logLine(std::format_string<Arguments...> format, Arguments&&... arguments)
    {
        runner().Log(std::format(format, std::forward<Arguments>(arguments)...));
    }
}
