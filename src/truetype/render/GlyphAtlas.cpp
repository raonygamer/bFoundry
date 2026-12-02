#include "GlyphAtlas.hpp"
#include <algorithm>
#include <cstring>

namespace fonts
{
    bool GlyphAtlas::initialize(ID3D12Device& device)
    {
        D3D12_HEAP_PROPERTIES memory{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = desc.Height = Size;
        desc.MipLevels = desc.DepthOrArraySize = 1;
        desc.Format = DXGI_FORMAT_R8_UNORM;
        desc.SampleDesc.Count = 1;
        if (FAILED(device.CreateCommittedResource(&memory, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&m_Texture))))
            return false;
        const D3D12_DESCRIPTOR_HEAP_DESC heap{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
        if (FAILED(device.CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_Heap))))
            return false;
        device.CreateShaderResourceView(m_Texture.Get(), nullptr, m_Heap->GetCPUDescriptorHandleForHeapStart());
        return true;
    }

    GlyphAtlas::Result GlyphAtlas::obtain(const blackout::OutputFrame& frame, IDWriteFactory2& factory, IDWriteFontFace& face, std::uint16_t glyph, std::uint16_t emQuarters, bool sideways, AtlasGlyph& out)
    {
        const Key key{ &face, glyph, emQuarters, sideways };
        for (auto& region : m_Regions)
        {
            auto found = region.Entries.find(key);
            if (found == region.Entries.end())
                continue;
            out = found->second.Glyph;
            region.LastUse = m_Batch;
            return Result::Found;
        }
        auto mask = GlyphRasterizer::render(factory, face, glyph, emQuarters * 0.25f, sideways);
        if (!mask)
            return Result::Unavailable;
        const auto w = mask->width() + 2, h = mask->height() + 2;
        if (w > s_PageSize || h > s_PageSize)
            return Result::Unavailable;
        Region* selected = nullptr;
        std::uint32_t x{}, y{};
        for (auto& region : m_Regions)
        {
            x = region.X;
            y = region.Y;
            if (x + w > s_PageSize)
            {
                x = 0;
                y += region.RowHeight;
            }
            if (y + h <= s_PageSize && region.Entries.size() < 16384)
            {
                selected = &region;
                break;
            }
        }
        if (!selected)
        {
            auto& oldest = *std::min_element(m_Regions.begin(), m_Regions.end(), [](auto& left, auto& right)
            {
                return left.LastUse < right.LastUse;
            });
            if (oldest.used(m_Batch))
                return Result::Flush;
            selected = &oldest;
            oldest = {};
            x = y = 0;
        }
        auto& region = *selected;
        const auto index = static_cast<unsigned>(&region - m_Regions.data());
        const auto left = (index % 2) * s_PageSize + x, top = (index / 2) * s_PageSize + y;
        out = { mask->Bounds, static_cast<std::uint16_t>(left + 1), static_cast<std::uint16_t>(top + 1) };
        if (!mask->Coverage.empty())
        {
            const auto pitch = (w + 255) & ~255u;
            blackout::FrameUpload allocation{};
            if (!frame.allocate(std::uint64_t(pitch) * h, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, allocation))
                return Result::Unavailable;
            auto* data = static_cast<std::uint8_t*>(allocation.Data);
            std::memset(data, 0, w);
            std::memset(data + (h - 1) * pitch, 0, w);
            for (std::uint32_t row = 0; row < h - 2; ++row)
            {
                auto* line = data + (row + 1) * pitch;
                line[0] = line[w - 1] = 0;
                std::memcpy(line + 1, mask->Coverage.data() + row * (w - 2), w - 2);
            }
            D3D12_TEXTURE_COPY_LOCATION source{ allocation.Resource, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
            source.PlacedFootprint = { allocation.Offset, { DXGI_FORMAT_R8_UNORM, w, h, 1, pitch } };
            m_Transfers.push_back({ source, left, top });
        }
        region.Entries.emplace(key, Entry{ &face, out });
        region.LastUse = m_Batch;
        region.RowHeight = y == region.Y ? std::max(region.RowHeight, h) : h;
        region.X = x + w;
        region.Y = y;
        return Result::Found;
    }

    void GlyphAtlas::upload(ID3D12GraphicsCommandList& commands)
    {
        if (m_Transfers.empty())
            return;
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition = { m_Texture.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST };
        commands.ResourceBarrier(1, &barrier);
        D3D12_TEXTURE_COPY_LOCATION dest{ m_Texture.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        for (const auto& transfer : m_Transfers)
            commands.CopyTextureRegion(&dest, transfer.X, transfer.Y, 0, &transfer.Source, nullptr);
        std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
        commands.ResourceBarrier(1, &barrier);
        m_Transfers.clear();
    }

    void GlyphAtlas::finishBatch()
    {
        ++m_Batch;
    }
}
