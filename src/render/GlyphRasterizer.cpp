#include "GlyphRasterizer.hpp"
#include <cmath>

namespace fonts
{
    std::optional<GlyphMask> GlyphRasterizer::render(IDWriteFactory2& factory, IDWriteFontFace& face, std::uint16_t glyph, float emPixels, bool sideways, const DWRITE_MATRIX* transform)
    {
        if (!std::isfinite(emPixels) || emPixels <= 0)
            return {};
        constexpr float advance{};
        constexpr DWRITE_GLYPH_OFFSET offset{};
        DWRITE_GLYPH_RUN run{ &face, emPixels, 1, &glyph, &advance, &offset, sideways, 0 };
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        if (FAILED(factory.CreateGlyphRunAnalysis(&run, transform, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DISABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0, 0, &analysis)))
            return {};
        GlyphMask mask;
        constexpr auto type = DWRITE_TEXTURE_ALIASED_1x1;
        if (FAILED(analysis->GetAlphaTextureBounds(type, &mask.Bounds)))
            return {};
        const auto w = static_cast<std::int64_t>(mask.Bounds.right) - mask.Bounds.left;
        const auto h = static_cast<std::int64_t>(mask.Bounds.bottom) - mask.Bounds.top;
        if (w < 0 || h < 0 || w > 16384 || h > 16384 || w * h > 16 * 1024 * 1024)
            return {};
        if (!w || !h)
            return mask;
        mask.Coverage.resize(static_cast<std::size_t>(w * h));
        if (FAILED(analysis->CreateAlphaTexture(type, &mask.Bounds, mask.Coverage.data(), static_cast<UINT32>(mask.Coverage.size()))))
            return {};
        return mask;
    }
}
