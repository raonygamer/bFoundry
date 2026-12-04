#include "SceneResources.hpp"
#include "Resources.hpp"
#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace preview
{
    namespace
    {
        constexpr std::uint64_t align(std::uint64_t value, std::uint64_t alignment)
        {
            return (value + alignment - 1) / alignment * alignment;
        }

        // the opaque surfaces as one triangle list with their base vertices applied, for passes that trace them;
        // the strips' degenerate triangles that join them are left out
        std::vector<std::uint32_t> solid(const PreviewScene& scene)
        {
            std::vector<std::uint32_t> list;
            for (const auto& draw : scene.Draws)
            {
                if (draw.Surface != SceneDraw::Kind::Opaque)
                    continue;
                const auto* strip = scene.Indices.data() + draw.FirstIndex;
                for (std::uint32_t i = 2; i < draw.IndexCount; ++i)
                {
                    std::uint32_t a = strip[i - 2], b = strip[i - 1];
                    const std::uint32_t c = strip[i];
                    if (a == b || b == c || a == c)
                        continue;
                    // every other triangle of a strip turns the other way
                    if (i % 2)
                        std::swap(a, b);
                    for (const auto index : { a, b, c }) list.push_back(std::uint32_t(draw.BaseVertex) + index);
                }
            }
            return list;
        }
    }

    bool SceneResources::prepare(ID3D12Device& device, const PreviewScene& scene, std::span<const textures::Image* const> images)
    {
        const std::uint64_t vertexBytes = scene.Vertices.size() * sizeof(SceneVertex), indexBytes = scene.Indices.size() * 2;
        if (!vertexBytes || !indexBytes || images.size() != scene.Textures.size())
            return false;
        m_Device = &device;
        static constexpr std::uint8_t s_White[]{ 255, 255, 255, 255 };
        static constexpr blackout::TextureLevel s_WhiteLevel{ s_White, 4, 1 };
        std::vector<TextureUpload::Entry> entries;
        entries.reserve(images.size() + 1);
        entries.push_back({ 0, { textures::format::BGRA8, 1, 1, 1, &s_WhiteLevel } });
        for (std::size_t i = 0; i < images.size(); ++i) entries.push_back({ std::uint32_t(i + 1), images[i]->view() });

        const auto traced = solid(scene);
        const std::uint64_t tracedBytes = traced.size() * sizeof(std::uint32_t);

        // one upload buffer holds the geometry and after it every level of every texture
        m_TracedOffset = align(align(vertexBytes, 4) + indexBytes, 4);
        m_GeometryBytes = m_TracedOffset + tracedBytes;
        m_Upload = std::make_unique<TextureUpload>();
        m_Geometry = createBuffer(device, D3D12_HEAP_TYPE_DEFAULT, m_GeometryBytes, D3D12_RESOURCE_STATE_COPY_DEST);
        m_Views = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, std::uint32_t(entries.size()), false);
        if (!m_Geometry || !m_Views || !m_Upload->prepare(device, entries, m_GeometryBytes))
            return false;
        std::memcpy(m_Upload->leading(), scene.Vertices.data(), vertexBytes);
        std::memcpy(m_Upload->leading() + align(vertexBytes, 4), scene.Indices.data(), indexBytes);
        if (tracedBytes)
            std::memcpy(m_Upload->leading() + m_TracedOffset, traced.data(), tracedBytes);
        m_VertexCount = std::uint32_t(scene.Vertices.size());
        m_TracedCount = std::uint32_t(traced.size());

        m_DescriptorSize = device.GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        m_Textures.resize(entries.size());
        auto view = m_Views->GetCPUDescriptorHandleForHeapStart();
        for (std::size_t i = 0; i < m_Upload->size(); ++i, view.ptr += m_DescriptorSize)
        {
            m_Textures[i] = m_Upload->texture(i);
            device.CopyDescriptorsSimple(1, view, m_Upload->view(i), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        }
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

    bool SceneResources::traced(blackout::PreviewGeometry& geometry) const
    {
        if (m_Upload || !m_Geometry || !m_TracedCount)
            return false;
        const auto address = m_Geometry->GetGPUVirtualAddress();
        geometry = { m_Geometry.Get(), address, sizeof(SceneVertex), m_VertexCount, address + m_TracedOffset, m_TracedCount, geometry.Revision };
        return true;
    }

    bool SceneResources::record(const blackout::OutputFrame& frame)
    {
        if (!m_Upload || frame.Device != m_Device)
            return false;
        auto& commands = *frame.Commands;
        m_Upload->record(frame);
        commands.CopyBufferRegion(m_Geometry.Get(), 0, m_Upload->source(), 0, m_GeometryBytes);
        transition(commands, *m_Geometry.Get(), D3D12_RESOURCE_STATE_COPY_DEST, s_GeometryRead);
        m_Upload.reset();
        return publishViews(frame);
    }

    bool SceneResources::replace(const blackout::OutputFrame& frame, TextureUpload& textures)
    {
        if (m_Upload || !m_Heap || textures.device() != m_Device || frame.Device != m_Device)
            return false;
        textures.record(frame);
        for (std::size_t i = 0; i < textures.size(); ++i)
        {
            const auto slot = textures.slot(i) + 1;
            if (slot >= m_Textures.size())
                continue;
            if (m_Textures[slot])
                frame.retain(m_Textures[slot].Get());
            m_Textures[slot] = textures.texture(i);
            auto view = m_Views->GetCPUDescriptorHandleForHeapStart();
            view.ptr += std::uint64_t(slot) * m_DescriptorSize;
            m_Device->CopyDescriptorsSimple(1, view, textures.view(i), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        }
        return publishViews(frame);
    }

    bool SceneResources::publishViews(const blackout::OutputFrame& frame)
    {
        // a heap a command list has bound is not written again, so the shaders are given a new one
        if (m_Heap)
            frame.retain(m_Heap.Get());
        m_Heap = createDescriptorHeap(*m_Device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, std::uint32_t(m_Textures.size()), true);
        if (!m_Heap)
            return false;
        m_Device->CopyDescriptorsSimple(std::uint32_t(m_Textures.size()), m_Heap->GetCPUDescriptorHandleForHeapStart(), m_Views->GetCPUDescriptorHandleForHeapStart(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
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
