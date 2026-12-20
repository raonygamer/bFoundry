#include <foundry/platform/HardwareSample.hpp>

#include <android/thermal.h>
#include <array>
#include <cmath>
#include <fstream>

namespace foundry::platform
{
    HardwareSample HardwareSample::Read()
    {
        HardwareSample sample;
        if (auto* manager = AThermal_acquireManager())
        {
            constexpr std::array<std::string_view, 7> Levels = { "NONE", "LIGHT", "MODERATE", "SEVERE", "CRITICAL", "EMERGENCY", "SHUTDOWN" };
            const auto status = static_cast<unsigned>(AThermal_getCurrentThermalStatus(manager));
            if (status < Levels.size())
                sample.Throttle = Levels[status];
            const float pressure = AThermal_getThermalHeadroom(manager, 0);
            if (std::isfinite(pressure) && pressure >= 0)
                sample.Heat = pressure;
            AThermal_releaseManager(manager);
        }
        // Some Adreno kernels expose these to apps. A shell reading alone
        // does not imply the game has permission to read the same counter.
        int value = 0;
        if (std::ifstream("/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage") >> value && value >= 0 && value <= 100)
            sample.GPUBusy = value;
        if (std::ifstream("/sys/class/kgsl/kgsl-3d0/clock_mhz") >> value && value > 0)
            sample.GPUMHz = value;
        if (std::ifstream("/sys/class/kgsl/kgsl-3d0/max_clock_mhz") >> value && value > 0)
            sample.GPULimit = value;
        return sample;
    }
}
