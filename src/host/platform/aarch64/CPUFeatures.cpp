#include <foundry/host/platform/CPUFeatures.hpp>

namespace foundry::host::platform
{
    const CPUFeatures& GetCPUFeatures() noexcept
    {
        // The features it describes are amd64's; this processor has none of them.
        static const CPUFeatures Features;
        return Features;
    }
}
