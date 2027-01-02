#include <foundry/host/render/vulkan/VulkanRenderer.hpp>

#include <cstring>

namespace foundry::host::render
{
    bool VulkanRenderer::CreateVisibility(VkShaderModule module)
    {
        static_assert(sizeof(Frustum) == 96 && sizeof(DrawBounds) == 16 && sizeof(IndexedDraw) == 20);
        const auto& vk = *vulkan;
        if (!visibilitySet)
        {
            const VkDescriptorSetLayoutBinding binding = { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr };
            const VkDescriptorSetLayoutCreateInfo set = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                .bindingCount = 1,
                .pBindings = &binding,
            };
            VkDescriptorSetLayout result = VK_NULL_HANDLE;
            if (vk.CreateDescriptorSetLayout(device, &set, nullptr, &result) != VK_SUCCESS)
                return false;
            visibilitySet = result;
        }
        if (!visibilityLayout)
        {
            const VkPushConstantRange planes = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Frustum) };
            const VkPipelineLayoutCreateInfo layout = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = 1,
                .pSetLayouts = &visibilitySet,
                .pushConstantRangeCount = 1,
                .pPushConstantRanges = &planes,
            };
            VkPipelineLayout result = VK_NULL_HANDLE;
            if (vk.CreatePipelineLayout(device, &layout, nullptr, &result) != VK_SUCCESS)
                return false;
            visibilityLayout = result;
        }
        const VkComputePipelineCreateInfo create = {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName = "main",
            },
            .layout = visibilityLayout,
        };
        VkPipeline result = VK_NULL_HANDLE;
        if (vk.CreateComputePipelines(device, VK_NULL_HANDLE, 1, &create, nullptr, &result) != VK_SUCCESS)
            return false;
        visibilityPipeline = result;
        return true;
    }

    bool VulkanRenderer::DrawVisible(const IndexedBatch& indexed)
    {
        // A small run costs less to test in playback than to split rendering for a dispatch.
        constexpr std::size_t GroupSize = 64;
        constexpr std::size_t MinimumGroups = 2;
        const auto count = indexed.Ranges.size();
        if (!visibilityPipeline || count < MinimumGroups * GroupSize || count > indirectLimit || count > 65535 * GroupSize)
            return false;
        const auto bytes = indexed.Ranges.size_bytes() + indexed.Bounds.size_bytes();
        if (bytes > capabilities.MaxVertexStorageBytes)
            return false;

        const auto packet = Stream(bytes, storageAlignment);
        if (!packet.Buffer)
            return false;
        const auto set = AllocateSet(visibilitySet);
        if (!set)
            return false;
        // The compute shader can only mask instance counts. Preserve section order, offsets and base instances.
        std::memcpy(packet.Pointer, indexed.Ranges.data(), indexed.Ranges.size_bytes());
        std::memcpy(packet.Pointer + indexed.Ranges.size_bytes(), indexed.Bounds.data(), indexed.Bounds.size_bytes());
        const VkDescriptorBufferInfo storage = { packet.Buffer, packet.Offset, bytes };
        const VkWriteDescriptorSet write = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = set,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pBufferInfo = &storage,
        };
        const auto& vk = *vulkan;
        vk.UpdateDescriptorSets(device, 1, &write, 0, nullptr);
        SuspendRendering();
        const auto commands = frame->Commands;
        vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, visibilityPipeline);
        vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, visibilityLayout, 0, 1, &set, 0, nullptr);
        vk.CmdPushConstants(commands, visibilityLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Frustum), indexed.Camera);
        vk.CmdDispatch(commands, static_cast<std::uint32_t>((count + GroupSize - 1) / GroupSize), 1, 1);
        const VkBufferMemoryBarrier2 barrier = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            .srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
            .dstAccessMask = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .buffer = packet.Buffer,
            .offset = packet.Offset,
            .size = indexed.Ranges.size_bytes(),
        };
        const VkDependencyInfo dependency = {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .bufferMemoryBarrierCount = 1,
            .pBufferMemoryBarriers = &barrier,
        };
        vk.CmdPipelineBarrier2(commands, &dependency);
        ResumeRendering();
        vk.CmdDrawIndexedIndirect(commands, packet.Buffer, packet.Offset, static_cast<std::uint32_t>(count), sizeof(IndexedDraw));
        return true;
    }
}
