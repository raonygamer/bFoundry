#include <foundry/host/platform/VulkanLibrary.hpp>

namespace foundry::host::platform
{
    std::optional<runner::platform::SharedLibrary> OpenVulkanLibrary()
    {
        for (const char* name : { "libvulkan.so.1", "libvulkan.so" })
        {
            if (std::expected<runner::platform::SharedLibrary, std::string> library = runner::platform::SharedLibrary::Open(name))
            {
                return std::move(*library);
            }
        }
        return std::nullopt;
    }
}
