#pragma once

#include <foundry/Export.hpp>

#include <optional>
#include <string_view>

namespace foundry::platform
{
    /// System readings, independent of the renderer's Vulkan timestamps.
    struct FOUNDRY_API HardwareSample
    {
        std::optional<int> CPUDegrees; ///< CPU package temperature in degrees Celsius.
        std::optional<int> GPUDegrees; ///< GPU temperature in degrees Celsius.
        std::optional<int> GPUBusy;    ///< Device-wide utilization in percent.
        std::optional<int> GPUMHz;     ///< Current device clock in MHz.
        std::optional<float> Heat;     ///< Thermal pressure, where one means severe throttling.
        std::string_view Throttle;     ///< OS thermal severity, empty when unsupported.
        std::optional<int> GPULimit;   ///< Current GPU clock ceiling in MHz.

        /// Reads available sensors on the performance worker at most once per second.
        /// @return Absent values for unsupported or inaccessible sensors.
        static HardwareSample Read();
    };
}
