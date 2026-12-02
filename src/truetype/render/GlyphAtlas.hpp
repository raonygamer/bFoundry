#pragma once
#include "GlyphRasterizer.hpp"
#include <array>
#include <blackout/OutputPass.hpp>
#include <d3d12.h>
#include <map>

namespace fonts
{
    struct AtlasGlyph
    {
        RECT Bounds{};
        std::uint16_t X{}, Y{};
    };

    class GlyphAtlas
    {
    public:
        static constexpr std::uint32_t Size = 2048;
        bool initialize(ID3D12Device& device);
        enum class Result
        {
            Found,
            Flush,
            Unavailable
        };
        Result obtain(const blackout::OutputFrame& frame, IDWriteFactory2& factory, IDWriteFontFace& face, std::uint16_t glyph, std::uint16_t emQuarters, bool sideways, AtlasGlyph& out);
        void upload(ID3D12GraphicsCommandList& commands);
        void finishBatch();

        ID3D12DescriptorHeap* heap() const
        {
            return m_Heap.Get();
        }

        ID3D12Resource* texture() const
        {
            return m_Texture.Get();
        }

    private:
        static constexpr std::uint32_t s_PageSize = Size / 2;

        struct Key
        {
            IDWriteFontFace* Face;
            std::uint16_t Glyph, EmQuarters;
            bool Sideways;
            auto operator<=>(const Key&) const = default;
        };

        struct Entry
        {
            ComPtr<IDWriteFontFace> Face;
            AtlasGlyph Glyph;
        };

        struct Region
        {
            std::map<Key, Entry> Entries;
            std::uint64_t LastUse{};
            std::uint32_t X{}, Y{}, RowHeight{};

            bool used(std::uint64_t batch) const
            {
                return LastUse == batch;
            }
        };

        struct Transfer
        {
            D3D12_TEXTURE_COPY_LOCATION Source;
            std::uint32_t X, Y;
        };

        ComPtr<ID3D12Resource> m_Texture;
        ComPtr<ID3D12DescriptorHeap> m_Heap;
        std::array<Region, 4> m_Regions{};
        std::vector<Transfer> m_Transfers;
        std::uint64_t m_Batch{ 1 };
    };
}
