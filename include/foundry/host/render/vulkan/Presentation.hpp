#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/PassObserver.hpp>
#include <vulkan/vulkan.h>

/// Rendering services owned by the host.
namespace foundry::host::render
{
    /// Owner of the device timeline.
    class VulkanRenderer;
}

/// Vulkan swapchain integration for pass observers.
namespace foundry::host::render::vulkan
{
    /// A device queue reserved for a single submission path.
    struct Queue
    {
        VkQueue Handle = VK_NULL_HANDLE; ///< Borrowed from the renderer.
        std::uint32_t Family = 0;        ///< Device queue family.
    };

    /// Three distinct queues, with compute on the drawing queue and surface support on the presenting queue.
    struct PresentationQueues
    {
        Queue Drawing;     ///< Submissions recorded by the renderer.
        Queue Presenting;  ///< Private queue with surface and transfer support.
        Queue Acquisition; ///< Private queue for asynchronous acquisition.
    };

    /// Borrowed entry points belonging to a replacement swapchain.
    struct SwapchainFunctions
    {
        PFN_vkGetSwapchainImagesKHR Images = nullptr;                ///< Enumerates replacement images.
        PFN_vkAcquireNextImageKHR Acquire = nullptr;                 ///< Returns the next available image.
        PFN_vkQueuePresentKHR Present = nullptr;                     ///< Queues a completed frame.
        VkImageLayout FinalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; ///< Layout expected by the receiver at queue handoff.
    };

    /// A submitted point on the renderer's frame timeline. Copies remain valid until the provider finishes Drain.
    class FOUNDRY_API FrameCompletion
    {
    public:
        /// Waits for this submission alone. May run on a presentation worker.
        /// @return VK_SUCCESS on completion, VK_NOT_READY for an empty point, or the Vulkan wait error.
        VkResult Wait() const noexcept;

    private:
        friend class render::VulkanRenderer;
        const VulkanRenderer* renderer = nullptr; ///< Owns the timeline and its device dispatch table.
        std::uint64_t value = 0;                  ///< Immutable once handed to a worker.
    };

    /// Optional handoff between a presenter and the drawing submission on the playback thread.
    /// The renderer clears this before Prepare. Supply both binary semaphores there for an extra
    /// swapchain transfer, or leave both empty. Copy Completion in Present before passing work to another thread.
    struct PresentationSubmission
    {
        VkSemaphore Acquired = VK_NULL_HANDLE; ///< Wait at the transfer stage. Reuse after the frame slot retires.
        VkSemaphore Rendered = VK_NULL_HANDLE; ///< Signal after all commands. Reuse only after reacquiring the image.
        FrameCompletion Completion;            ///< Available in Present even when there was no extra transfer.
    };

    /// Optional device presentation integration for a pass observer. All calls run on the playback thread.
    class FOUNDRY_API Presentation
    {
    public:
        /// @param backend Current playback backend.
        /// @return True if a surface and independent queues are available.
        static bool IsAvailable(Backend& backend) noexcept;
        /// Selects a replacement at the next presentation. Removal of the observer releases it automatically.
        /// @param backend Current playback backend.
        /// @param owner Registered observer retaining the implementation.
        /// @param provider Presentation implementation, or null to resume ordinary presentation.
        /// @return False if unsupported or in use by a different observer.
        static bool Select(Backend& backend, PassObserver& owner, Presentation* provider) noexcept;

        /// Selects a presenter that shares the renderer's final drawing submission.
        /// @param backend Current playback backend.
        /// @param owner Registered observer retaining the implementation.
        /// @param provider Presentation implementation, or null to resume ordinary presentation.
        /// @param submission Optional storage owned by the provider for the duration of its selection.
        /// @return False if unsupported or in use by a different observer.
        static bool Select(Backend& backend, PassObserver& owner, Presentation* provider, PresentationSubmission* submission) noexcept;

        /// @param info Requested swapchain. No previous chain is live.
        /// @param queues Renderer queues reserved for this provider.
        /// @param functions Replacement operations, valid until Close.
        /// @return Owned swapchain, or null to fall back to ordinary presentation.
        virtual VkSwapchainKHR Open(const VkSwapchainCreateInfoKHR& info, const PresentationQueues& queues, SwapchainFunctions& functions) noexcept = 0;
        /// @param commands Command buffer before the final transfer.
        /// @param frame Completed image and frame identity.
        virtual void Prepare(VkCommandBuffer commands, const PresentInfo& frame) noexcept = 0;
        /// Quiesces background submissions before device idle.
        virtual void Drain() noexcept = 0;
        /// Releases the swapchain and callbacks after idle.
        virtual void Close() noexcept = 0;

    protected:
        /// Lifetime belongs to the observer.
        ~Presentation() = default;
    };
}
