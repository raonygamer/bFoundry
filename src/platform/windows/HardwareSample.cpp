#include <foundry/platform/HardwareSample.hpp>

namespace foundry::platform
{
    HardwareSample HardwareSample::Read()
    {
        // No platform-wide temperature source for the active Vulkan device.
        return {};
    }
}
