#pragma once

#include <runner/platform/SharedLibrary.hpp>

#include <optional>

namespace foundry::host::platform
{
    /// Tries the system Vulkan loader names for this platform.
    ///
    /// @return First library that loaded, or no value if none did.
    std::optional<runner::platform::SharedLibrary> OpenVulkanLibrary();
}
