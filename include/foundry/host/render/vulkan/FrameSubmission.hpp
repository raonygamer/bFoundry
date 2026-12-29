#pragma once

#include <foundry/host/render/vulkan/Presentation.hpp>

#include <array>
#include <span>

/// Final drawing batch for the Vulkan renderer.
namespace foundry::host::render::vulkan
{
    /// Dependencies of one frame, including any optional work recorded by its presenter.
    struct FrameSubmission
    {
        VkSemaphore Timeline = VK_NULL_HANDLE;                ///< Renderer timeline signalled by every frame.
        std::uint64_t Value = 0;                              ///< Next point on the timeline.
        VkSemaphore Computed = VK_NULL_HANDLE;                ///< Binary semaphore of the independent compute batch.
        VkPipelineStageFlags2 Consumers = 0;                  ///< First consumers, zero when compute ran inline.
        VkSemaphore Acquired = VK_NULL_HANDLE;                ///< Source image acquisition, null offscreen.
        VkSemaphore Rendered = VK_NULL_HANDLE;                ///< Source image presentation signal.
        const PresentationSubmission* Presentation = nullptr; ///< Optional second transfer on the same command buffer.
    };

    /// Storage for at most two image transfers, one compute dependency and one frame timeline.
    class FrameSemaphores
    {
    public:
        /// @param frame Dependencies for the final drawing batch.
        /// @param commands Command buffers to execute in order.
        /// @return A submission borrowing this storage and @p commands until the queue call returns.
        VkSubmitInfo2 Prepare(const FrameSubmission& frame, std::span<const VkCommandBufferSubmitInfo> commands) & noexcept
        {
            VkSubmitInfo2 submit = {};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
            submit.pWaitSemaphoreInfos = waits.data();
            submit.commandBufferInfoCount = static_cast<std::uint32_t>(commands.size());
            submit.pCommandBufferInfos = commands.data();
            submit.pSignalSemaphoreInfos = signals.data();

            signals[submit.signalSemaphoreInfoCount++] = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = frame.Timeline, .value = frame.Value, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT };
            if (frame.Acquired)
            {
                const auto transfer = [&](VkSemaphore acquired, VkSemaphore rendered)
                {
                    waits[submit.waitSemaphoreInfoCount++] = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = acquired, .stageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT };
                    signals[submit.signalSemaphoreInfoCount++] = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = rendered, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT };
                };
                transfer(frame.Acquired, frame.Rendered);
                if (frame.Presentation && frame.Presentation->Acquired && frame.Presentation->Rendered)
                    transfer(frame.Presentation->Acquired, frame.Presentation->Rendered);
            }
            if (frame.Consumers)
                waits[submit.waitSemaphoreInfoCount++] = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = frame.Computed, .stageMask = frame.Consumers };
            return submit;
        }

    private:
        std::array<VkSemaphoreSubmitInfo, 3> waits;   ///< Initialised up to the returned wait count.
        std::array<VkSemaphoreSubmitInfo, 3> signals; ///< Initialised up to the returned signal count.
    };
}
