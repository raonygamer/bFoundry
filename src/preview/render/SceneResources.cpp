#include "SceneResources.hpp"
#include "Resources.hpp"
#include <algorithm>
#include <cstring>

namespace preview
{
    namespace
    {
        constexpr std::uint64_t align(std::uint64_t value, std::uint64_t alignment)
        {
            return (value + alignment - 1) / alignment * alignment;
        }

        struct Pending
        {
            blackout::TextureImage Image;
            std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> Footprints;
        };
    }

    bool SceneResources::upload(const blackout::OutputFrame& frame, const PreviewScene& scene)
    {
        auto& device = *frame.Device;
        auto& commands = *frame.Commands;
        const std::uint64_t vertexBytes = scene.Vertices.size() * sizeof(SceneVertex), indexBytes = scene.Indices.size() * 2;
        if (!vertexBytes || !indexBytes)
            return false;
        static constexpr std::uint8_t s_White[]{ 255, 255, 255, 255 };
        static constexpr blackout::TextureLevel s_WhiteLevel{ s_White, 4, 1 };
        std::vector<Pending> pending(scene.Textures.size() + 1);
        pending[0].Image = { textures::format::BGRA8, 1, 1, 1, &s_WhiteLevel };
        for (std::size_t i = 0; i < scene.Textures.size(); ++i) pending[i + 1].Image = scene.Textures[i].view();

        // one upload buffer holds the geometry and after it every level of every texture
        const std::uint64_t geometryBytes = align(vertexBytes, 4) + indexBytes;
        std::uint64_t total = geometryBytes;
        m_Textures.resize(pending.size());
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            const auto& image = pending[i].Image;
            D3D12_RESOURCE_DESC description{};
            description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            description.Width = image.Width;
            description.Height = image.Height;
            description.DepthOrArraySize = 1;
            description.MipLevels = std::uint16_t(image.LevelCount);
            description.Format = DXGI_FORMAT(image.Format);
            description.SampleDesc.Count = 1;
            const D3D12_HEAP_PROPERTIES properties{ D3D12_HEAP_TYPE_DEFAULT };
            if (FAILED(device.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_Textures[i]))))
                return false;
            total = align(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
            pending[i].Footprints.resize(image.LevelCount);
            std::uint64_t bytes{};
            device.GetCopyableFootprints(&description, 0, image.LevelCount, total, pending[i].Footprints.data(), nullptr, nullptr, &bytes);
            total += bytes;
        }
        const auto source = createBuffer(device, D3D12_HEAP_TYPE_UPLOAD, total, D3D12_RESOURCE_STATE_GENERIC_READ);
        m_Geometry = createBuffer(device, D3D12_HEAP_TYPE_DEFAULT, geometryBytes, D3D12_RESOURCE_STATE_COPY_DEST);
        m_Heap = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, std::uint32_t(pending.size()), true);
        std::uint8_t* mapped{};
        const D3D12_RANGE none{};
        if (!source || !m_Geometry || !m_Heap || FAILED(source->Map(0, &none, reinterpret_cast<void**>(&mapped))))
            return false;
        std::memcpy(mapped, scene.Vertices.data(), vertexBytes);
        std::memcpy(mapped + align(vertexBytes, 4), scene.Indices.data(), indexBytes);

        m_DescriptorSize = device.GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        auto descriptor = m_Heap->GetCPUDescriptorHandleForHeapStart();
        for (std::size_t i = 0; i < pending.size(); ++i, descriptor.ptr += m_DescriptorSize)
        {
            const auto& image = pending[i].Image;
            for (std::uint32_t level = 0; level < image.LevelCount; ++level)
            {
                const auto& footprint = pending[i].Footprints[level];
                const auto& from = image.Levels[level];
                for (std::uint32_t row = 0; row < from.Rows; ++row)
                    std::memcpy(mapped + footprint.Offset + std::size_t(row) * footprint.Footprint.RowPitch, from.Data + std::size_t(row) * from.Pitch, from.Pitch);
                D3D12_TEXTURE_COPY_LOCATION to{ m_Textures[i].Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                to.SubresourceIndex = level;
                D3D12_TEXTURE_COPY_LOCATION copy{ source.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                copy.PlacedFootprint = footprint;
                commands.CopyTextureRegion(&to, 0, 0, 0, &copy, nullptr);
            }
            transition(commands, *m_Textures[i].Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            device.CreateShaderResourceView(m_Textures[i].Get(), nullptr, descriptor);
        }
        source->Unmap(0, nullptr);
        commands.CopyBufferRegion(m_Geometry.Get(), 0, source.Get(), 0, geometryBytes);
        transition(commands, *m_Geometry.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_INDEX_BUFFER);
        frame.retain(source.Get());

        const auto address = m_Geometry->GetGPUVirtualAddress();
        m_VertexView = { address, std::uint32_t(vertexBytes), sizeof(SceneVertex) };
        m_IndexView = { address + align(vertexBytes, 4), std::uint32_t(indexBytes), DXGI_FORMAT_R16_UINT };
        m_Draws = scene.Draws;
        // opaque surfaces first, then those that blend over them
        std::ranges::stable_sort(m_Draws, {}, &SceneDraw::Surface);
        m_Sky = scene.Sky;
        m_Haze = scene.Haze;
        return true;
    }

    void SceneResources::retain(const blackout::OutputFrame& frame) const
    {
        if (m_Geometry)
            frame.retain(m_Geometry.Get());
        if (m_Heap)
            frame.retain(m_Heap.Get());
        for (const auto& texture : m_Textures)
            if (texture)
                frame.retain(texture.Get());
    }

    D3D12_GPU_DESCRIPTOR_HANDLE SceneResources::texture(std::int32_t index) const
    {
        auto handle = m_Heap->GetGPUDescriptorHandleForHeapStart();
        handle.ptr += std::uint64_t(index + 1) * m_DescriptorSize;
        return handle;
    }
}
