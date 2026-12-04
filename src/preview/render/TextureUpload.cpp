#include "TextureUpload.hpp"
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
    }

    bool TextureUpload::prepare(ID3D12Device& device, std::span<const Entry> entries, std::uint64_t leadingBytes)
    {
        m_Device = &device;
        m_Copies.resize(entries.size());
        std::uint64_t total = leadingBytes;
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const auto& image = entries[i].Image;
            D3D12_RESOURCE_DESC description{};
            description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            description.Width = image.Width;
            description.Height = image.Height;
            description.DepthOrArraySize = 1;
            description.MipLevels = std::uint16_t(image.LevelCount);
            description.Format = DXGI_FORMAT(image.Format);
            description.SampleDesc.Count = 1;
            auto& copy = m_Copies[i];
            copy.Slot = entries[i].Slot;
            const D3D12_HEAP_PROPERTIES properties{ D3D12_HEAP_TYPE_DEFAULT };
            if (FAILED(device.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&copy.Texture))))
                return false;
            total = align(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
            copy.Levels.resize(image.LevelCount);
            std::uint64_t bytes{};
            device.GetCopyableFootprints(&description, 0, image.LevelCount, total, copy.Levels.data(), nullptr, nullptr, &bytes);
            total += bytes;
        }
        m_Source = createBuffer(device, D3D12_HEAP_TYPE_UPLOAD, std::max<std::uint64_t>(total, 1), D3D12_RESOURCE_STATE_GENERIC_READ);
        m_Views = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, std::uint32_t(std::max<std::size_t>(entries.size(), 1)), false);
        const D3D12_RANGE none{};
        if (!m_Source || !m_Views || FAILED(m_Source->Map(0, &none, reinterpret_cast<void**>(&m_Mapped))))
            return false;
        m_ViewSize = device.GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const auto& image = entries[i].Image;
            const auto& copy = m_Copies[i];
            for (std::uint32_t level = 0; level < image.LevelCount; ++level)
            {
                const auto& footprint = copy.Levels[level];
                const auto& from = image.Levels[level];
                for (std::uint32_t row = 0; row < from.Rows; ++row)
                    std::memcpy(m_Mapped + footprint.Offset + std::size_t(row) * footprint.Footprint.RowPitch, from.Data + std::size_t(row) * from.Pitch, from.Pitch);
            }
            device.CreateShaderResourceView(copy.Texture.Get(), nullptr, view(i));
        }
        return true;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE TextureUpload::view(std::size_t i) const
    {
        auto handle = m_Views->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += i * m_ViewSize;
        return handle;
    }

    void TextureUpload::record(const blackout::OutputFrame& frame)
    {
        auto& commands = *frame.Commands;
        if (m_Mapped)
        {
            m_Source->Unmap(0, nullptr);
            m_Mapped = nullptr;
        }
        for (const auto& copy : m_Copies)
        {
            for (std::uint32_t level = 0; level < copy.Levels.size(); ++level)
            {
                D3D12_TEXTURE_COPY_LOCATION to{ copy.Texture.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                to.SubresourceIndex = level;
                D3D12_TEXTURE_COPY_LOCATION from{ m_Source.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                from.PlacedFootprint = copy.Levels[level];
                commands.CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
            }
            transition(commands, *copy.Texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            frame.retain(copy.Texture.Get());
        }
        frame.retain(m_Source.Get());
    }
}
