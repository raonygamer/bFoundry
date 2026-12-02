#pragma once
#include "GlyphAtlas.hpp"
#include <span>

namespace fonts
{
    struct TextVertex
    {
        float X, Y, U, V;
        std::uint32_t RGBA;
    };

    class TextPipeline
    {
    public:
        bool initialize(ID3D12Device& device);
        void bind(const blackout::OutputFrame& frame, GlyphAtlas& atlas) const;
        void draw(const blackout::OutputFrame& frame, const blackout::FrameUpload& vertices, std::uint32_t first, std::uint32_t count, const D3D12_RECT& clip) const;

    private:
        ComPtr<ID3D12RootSignature> m_Root;
        ComPtr<ID3D12PipelineState> m_Pipeline;
    };
}
