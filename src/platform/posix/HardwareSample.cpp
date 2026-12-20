#include <foundry/platform/HardwareSample.hpp>

#include <filesystem>
#include <fstream>
#include <string>

namespace foundry::platform
{
    namespace
    {
        /// @param chip Hardware monitoring directory with the package or edge sensor.
        /// @return Whole degrees Celsius, when the sensor has a plausible reading.
        std::optional<int> Temperature(const std::filesystem::path& chip)
        {
            int value = 0;
            if (std::ifstream(chip / "temp1_input") >> value && value > 0 && value < 200000)
                return (value + 500) / 1000;
            return {};
        }
    }

    HardwareSample HardwareSample::Read()
    {
        namespace fs = std::filesystem;
        HardwareSample sample;
        std::error_code error;
        unsigned adapters = 0;
        for (fs::directory_iterator entry("/sys/class/drm", error); !error && entry != fs::directory_iterator(); entry.increment(error))
        {
            const auto name = entry->path().filename().string();
            if (name.starts_with("card") && name.size() > 4 && name.find_first_not_of("0123456789", 4) == std::string::npos)
                ++adapters;
        }
        const bool single = !error && adapters == 1;
        for (fs::directory_iterator entry("/sys/class/hwmon", error); !error && entry != fs::directory_iterator(); entry.increment(error))
        {
            const auto& chip = entry->path();
            std::string driver;
            if (!(std::ifstream(chip / "name") >> driver))
                continue;
            if (driver == "coretemp" || driver == "k10temp")
                sample.CPUDegrees = Temperature(chip);
            if (single && (driver == "amdgpu" || driver == "nouveau"))
            {
                sample.GPUDegrees = Temperature(chip);
                int busy = 0;
                if (std::ifstream(chip / "device/gpu_busy_percent") >> busy && busy >= 0 && busy <= 100)
                    sample.GPUBusy = busy;
            }
        }
        return sample;
    }
}
