#pragma once
#include "truetype/fonts/FontEngine.hpp"

namespace fonts
{
    class FontFallback
    {
    public:
        static ComPtr<IDWriteFontFallback> create(IDWriteFactory5& factory, const FontFace& font);
    };
}
