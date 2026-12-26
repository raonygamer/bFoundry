#include <foundry/host/render/vulkan/VulkanLoader.hpp>

#include <foundry/host/platform/VulkanLibrary.hpp>

#include <utility>

namespace foundry::host::render
{
    std::unique_ptr<VulkanLoader> VulkanLoader::Load()
    {
        std::optional<runner::platform::SharedLibrary> library = platform::OpenVulkanLibrary();
        if (!library)
        {
            return nullptr;
        }
        const auto getInstanceProcAddr = library->FindFunction<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
        std::unique_ptr<VulkanLoader> loader(new VulkanLoader(std::move(*library)));
        loader->GetInstanceProcAddr = getInstanceProcAddr;
        if (!loader->GetInstanceProcAddr)
        {
            return nullptr;
        }
#define FOUNDRY_VULKAN_LOAD(name) loader->name = reinterpret_cast<PFN_vk##name>(loader->GetInstanceProcAddr(nullptr, "vk" #name));
        FOUNDRY_VULKAN_GLOBAL_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        // vkEnumerateInstanceVersion is missing from Vulkan 1.0 loaders, which are too old
        // for the renderer anyway.
        if (!loader->CreateInstance || !loader->EnumerateInstanceVersion)
        {
            return nullptr;
        }
        return loader;
    }

    VulkanLoader::VulkanLoader(runner::platform::SharedLibrary loaded) noexcept :
        library(std::move(loaded))
    {
    }

    VulkanLoader::~VulkanLoader() = default;

    bool VulkanLoader::LoadInstanceFunctions(VkInstance instance)
    {
        bool complete = true;
#define FOUNDRY_VULKAN_LOAD(name)                                                     \
    name = reinterpret_cast<PFN_vk##name>(GetInstanceProcAddr(instance, "vk" #name)); \
    complete = complete && name;
        FOUNDRY_VULKAN_INSTANCE_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        return complete;
    }

    void VulkanLoader::LoadDebugFunctions(VkInstance instance)
    {
#define FOUNDRY_VULKAN_LOAD(name) name = reinterpret_cast<PFN_vk##name>(GetInstanceProcAddr(instance, "vk" #name));
        FOUNDRY_VULKAN_DEBUG_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
    }

    bool VulkanLoader::LoadDeviceFunctions(VkDevice device)
    {
        bool complete = true;
#define FOUNDRY_VULKAN_LOAD(name)                                                 \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    complete = complete && name;
        FOUNDRY_VULKAN_DEVICE_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
#define FOUNDRY_VULKAN_LOAD(name, suffix)                                                 \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name #suffix)); \
    complete = complete && name;
        FOUNDRY_VULKAN_EXTENSION_DEVICE_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        return complete;
    }

    bool VulkanLoader::LoadSurfaceFunctions(VkInstance instance)
    {
        bool complete = true;
#define FOUNDRY_VULKAN_LOAD(name)                                                     \
    name = reinterpret_cast<PFN_vk##name>(GetInstanceProcAddr(instance, "vk" #name)); \
    complete = complete && name;
        FOUNDRY_VULKAN_SURFACE_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        return complete;
    }

    bool VulkanLoader::LoadSwapchainFunctions(VkDevice device)
    {
        bool complete = true;
#define FOUNDRY_VULKAN_LOAD(name)                                                 \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    complete = complete && name;
        FOUNDRY_VULKAN_SWAPCHAIN_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        return complete;
    }

    bool VulkanLoader::LoadPushDescriptorFunctions(VkDevice device)
    {
        bool complete = true;
#define FOUNDRY_VULKAN_LOAD(name)                                                 \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    complete = complete && name;
        FOUNDRY_VULKAN_PUSH_DESCRIPTOR_FUNCTIONS(FOUNDRY_VULKAN_LOAD)
#undef FOUNDRY_VULKAN_LOAD
        return complete;
    }
}
