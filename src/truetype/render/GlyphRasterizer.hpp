#pragma once
#include "truetype/fonts/FontEngine.hpp"
#include <optional>
#include <vector>

namespace fonts
{
    struct GlyphMask
    {
        RECT Bounds{};
        std::vector<std::uint8_t> Coverage;

        std::uint32_t width() const
        {
            return static_cast<std::uint32_t>(Bounds.right - Bounds.left);
        }

        std::uint32_t height() const
        {
            return static_cast<std::uint32_t>(Bounds.bottom - Bounds.top);
        }
    };

    class GlyphRasterizer
    {
    public:
        static std::optional<GlyphMask> render(IDWriteFactory2& factory, IDWriteFontFace& face, std::uint16_t glyph, float emPixels, bool sideways = false, const DWRITE_MATRIX* transform = nullptr);
    };
}
