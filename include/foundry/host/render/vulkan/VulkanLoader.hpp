#pragma once

#include <foundry/Export.hpp>

#include <runner/platform/SharedLibrary.hpp>

#include <vulkan/vulkan.h>

#include <memory>

/// Lists the Vulkan functions resolved before instance creation.
///
/// @param X Macro applied to each global entry point name.
#define FOUNDRY_VULKAN_GLOBAL_FUNCTIONS(X) \
    X(CreateInstance)                      \
    X(EnumerateInstanceVersion)            \
    X(EnumerateInstanceLayerProperties)    \
    X(EnumerateInstanceExtensionProperties)

/// Lists required functions resolved through the instance.
///
/// @param X Macro applied to each instance function name.
#define FOUNDRY_VULKAN_INSTANCE_FUNCTIONS(X)  \
    X(DestroyInstance)                        \
    X(EnumeratePhysicalDevices)               \
    X(GetPhysicalDeviceProperties)            \
    X(GetPhysicalDeviceFeatures2)             \
    X(GetPhysicalDeviceProperties2)           \
    X(GetPhysicalDeviceQueueFamilyProperties) \
    X(GetPhysicalDeviceMemoryProperties)      \
    X(GetPhysicalDeviceImageFormatProperties) \
    X(GetPhysicalDeviceFormatProperties)      \
    X(EnumerateDeviceExtensionProperties)     \
    X(CreateDevice)                           \
    X(GetDeviceProcAddr)

/// Lists VK_EXT_debug_utils functions for validation runs.
///
/// @param X Macro applied to each debug messenger function name.
#define FOUNDRY_VULKAN_DEBUG_FUNCTIONS(X) \
    X(CreateDebugUtilsMessengerEXT)       \
    X(DestroyDebugUtilsMessengerEXT)

/// Lists VK_KHR_surface operations for a windowed instance.
///
/// @param X Macro applied to each surface function name.
#define FOUNDRY_VULKAN_SURFACE_FUNCTIONS(X)    \
    X(DestroySurfaceKHR)                       \
    X(GetPhysicalDeviceSurfaceSupportKHR)      \
    X(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(GetPhysicalDeviceSurfaceFormatsKHR)      \
    X(GetPhysicalDeviceSurfacePresentModesKHR)

/// Lists VK_KHR_swapchain operations required for presentation.
///
/// @param X Macro applied to each swapchain function name.
#define FOUNDRY_VULKAN_SWAPCHAIN_FUNCTIONS(X) \
    X(CreateSwapchainKHR)                     \
    X(DestroySwapchainKHR)                    \
    X(GetSwapchainImagesKHR)                  \
    X(AcquireNextImageKHR)                    \
    X(QueuePresentKHR)

/// Lists core commands resolved through a logical device.
///
/// @param X Macro applied to each device function name.
#define FOUNDRY_VULKAN_DEVICE_FUNCTIONS(X) \
    X(DestroyDevice)                       \
    X(GetDeviceQueue)                      \
    X(DeviceWaitIdle)                      \
    X(CreateCommandPool)                   \
    X(DestroyCommandPool)                  \
    X(ResetCommandPool)                    \
    X(AllocateCommandBuffers)              \
    X(BeginCommandBuffer)                  \
    X(EndCommandBuffer)                    \
    X(CreateSemaphore)                     \
    X(DestroySemaphore)                    \
    X(CreateQueryPool)                     \
    X(DestroyQueryPool)                    \
    X(CmdResetQueryPool)                   \
    X(CmdWriteTimestamp)                   \
    X(GetQueryPoolResults)                 \
    X(CreateImage)                         \
    X(DestroyImage)                        \
    X(GetImageMemoryRequirements)          \
    X(AllocateMemory)                      \
    X(FreeMemory)                          \
    X(BindImageMemory)                     \
    X(CreateImageView)                     \
    X(DestroyImageView)                    \
    X(CmdClearAttachments)                 \
    X(CmdClearColorImage)                  \
    X(CmdBlitImage)                        \
    X(CmdCopyImage)                        \
    X(CreateBuffer)                        \
    X(DestroyBuffer)                       \
    X(GetBufferMemoryRequirements)         \
    X(BindBufferMemory)                    \
    X(MapMemory)                           \
    X(CreateShaderModule)                  \
    X(DestroyShaderModule)                 \
    X(CreateDescriptorSetLayout)           \
    X(DestroyDescriptorSetLayout)          \
    X(CreatePipelineLayout)                \
    X(DestroyPipelineLayout)               \
    X(CreateDescriptorPool)                \
    X(DestroyDescriptorPool)               \
    X(ResetDescriptorPool)                 \
    X(AllocateDescriptorSets)              \
    X(UpdateDescriptorSets)                \
    X(CreateSampler)                       \
    X(DestroySampler)                      \
    X(CreatePipelineCache)                 \
    X(DestroyPipelineCache)                \
    X(GetPipelineCacheData)                \
    X(CreateComputePipelines)              \
    X(CmdDispatch)                         \
    X(CmdPushConstants)                    \
    X(CreateGraphicsPipelines)             \
    X(DestroyPipeline)                     \
    X(CmdBindPipeline)                     \
    X(CmdBindDescriptorSets)               \
    X(CmdBindVertexBuffers)                \
    X(CmdBindIndexBuffer)                  \
    X(CmdDraw)                             \
    X(CmdDrawIndexedIndirect)              \
    X(CmdDrawIndexed)                      \
    X(CmdSetViewport)                      \
    X(CmdSetScissor)                       \
    X(CmdSetStencilCompareMask)            \
    X(CmdSetStencilWriteMask)              \
    X(CmdSetStencilReference)              \
    X(CmdSetDepthBias)                     \
    X(CmdSetBlendConstants)                \
    X(CmdCopyBufferToImage)                \
    X(CmdCopyBuffer)

/// Lists required extension commands promoted to core in Vulkan 1.2 or 1.3.
///
/// @param X Macro receiving the core name and the suffix used to look up the extension name.
#define FOUNDRY_VULKAN_EXTENSION_DEVICE_FUNCTIONS(X) \
    X(QueueSubmit2, KHR)                             \
    X(WaitSemaphores, KHR)                           \
    X(GetSemaphoreCounterValue, KHR)                 \
    X(CmdPipelineBarrier2, KHR)                      \
    X(CmdBeginRendering, KHR)                        \
    X(CmdEndRendering, KHR)                          \
    X(CmdSetCullMode, EXT)                           \
    X(CmdSetFrontFace, EXT)                          \
    X(CmdSetDepthTestEnable, EXT)                    \
    X(CmdSetDepthWriteEnable, EXT)                   \
    X(CmdSetDepthCompareOp, EXT)                     \
    X(CmdSetStencilTestEnable, EXT)                  \
    X(CmdSetStencilOp, EXT)                          \
    X(CmdSetDepthBiasEnable, EXT)

/// Lists optional device commands for pushing texture descriptors.
///
/// @param X Macro applied to each push descriptor function name.
#define FOUNDRY_VULKAN_PUSH_DESCRIPTOR_FUNCTIONS(X) \
    X(CmdPushDescriptorSetKHR)

namespace foundry::host::render
{
    /// Owns the system Vulkan library and the entry points resolved from it at run time.
    ///
    /// Dynamic lookup lets the runtime select another backend if Vulkan is unavailable. The loader prepends
    /// `vk` to each member name and appends the extension suffix where required.
    ///
    /// @note Keep the loader alive while calling its functions, and use each table with the instance or device it
    ///       was loaded for.
    class FOUNDRY_API VulkanLoader
    {
    public:
        /// Opens the platform loader and resolves the global entry points.
        ///
        /// @return Owned dispatch table or null if the library, instance resolver, instance creation or version
        ///         query is unavailable.
        static std::unique_ptr<VulkanLoader> Load();

        /// Releases the system loader after the renderer has destroyed its Vulkan objects.
        ~VulkanLoader();
        /// Prevents copying a dispatch table independently of the library it uses.
        VulkanLoader(const VulkanLoader&) = delete;
        /// Keeps resolved pointers tied to the original library.
        VulkanLoader& operator=(const VulkanLoader&) = delete;

        /// Resolves device discovery, feature queries and device creation operations.
        ///
        /// @param instance Live Vulkan instance for the requested entry points.
        /// @return True if every required instance entry point was found.
        bool LoadInstanceFunctions(VkInstance instance);
        /// Resolves optional debug messenger functions for validation runs, leaving missing entries null.
        ///
        /// @param instance Live Vulkan instance for the requested entry points.
        void LoadDebugFunctions(VkInstance instance);
        /// Resolves core and required extension operations for a logical device.
        ///
        /// @param device Live logical device with the relevant extensions enabled.
        /// @return True if every required device entry point was found.
        bool LoadDeviceFunctions(VkDevice device);
        /// Resolves the window surface queries and destruction operation.
        ///
        /// @param instance Live Vulkan instance for the requested entry points.
        /// @return True if every required surface function was found.
        bool LoadSurfaceFunctions(VkInstance instance);
        /// Resolves presentation and swapchain management operations.
        ///
        /// @param device Live logical device with the relevant extensions enabled.
        /// @return True if all required VK_KHR_swapchain functions are available.
        bool LoadSwapchainFunctions(VkDevice device);
        /// Resolves the optional texture descriptor push operation.
        ///
        /// @param device Live logical device with the relevant extensions enabled.
        /// @return True if the device exposes the push command.
        bool LoadPushDescriptorFunctions(VkDevice device);

        /// Resolver exported by the loader for global and instance function lookup.
        PFN_vkGetInstanceProcAddr GetInstanceProcAddr = nullptr;
/// Declares a typed dispatch slot initialized to null until lookup.
///
/// @param name Vulkan operation without the vk prefix.
#define FOUNDRY_VULKAN_MEMBER(name) PFN_vk##name name = nullptr;
        FOUNDRY_VULKAN_GLOBAL_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
        FOUNDRY_VULKAN_INSTANCE_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
        FOUNDRY_VULKAN_DEBUG_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
        FOUNDRY_VULKAN_DEVICE_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
/// Declares an extension dispatch slot under its promoted core name.
///
/// @param name Core function name used for the member and pointer type.
/// @param suffix Extension suffix used only during lookup.
#define FOUNDRY_VULKAN_EXTENSION_MEMBER(name, suffix) PFN_vk##name name = nullptr;
        FOUNDRY_VULKAN_EXTENSION_DEVICE_FUNCTIONS(FOUNDRY_VULKAN_EXTENSION_MEMBER)
#undef FOUNDRY_VULKAN_EXTENSION_MEMBER
        FOUNDRY_VULKAN_SURFACE_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
        FOUNDRY_VULKAN_SWAPCHAIN_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
        FOUNDRY_VULKAN_PUSH_DESCRIPTOR_FUNCTIONS(FOUNDRY_VULKAN_MEMBER)
#undef FOUNDRY_VULKAN_MEMBER

    private:
        /// Takes ownership of a library before resolving its Vulkan functions.
        ///
        /// @param loaded Open system Vulkan library.
        explicit VulkanLoader(runner::platform::SharedLibrary loaded) noexcept;

        runner::platform::SharedLibrary library; ///< Keeps the module supplying the dispatch table loaded.
    };
}
