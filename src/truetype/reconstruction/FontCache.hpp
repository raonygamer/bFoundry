#pragma once
#include "BitmapFace.hpp"
#include "truetype/fonts/FontEngine.hpp"
namespace fonts
{
    class FontCache
    {
    public:
        static std::shared_ptr<FontFace> reconstruct(const FontEngine& engine, const BitmapFace& source, std::string_view family);
    };
}
