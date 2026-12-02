#pragma once
#include "BitmapFace.hpp"
#include "truetype/fonts/FontEngine.hpp"

namespace fonts
{
    class FontCache
    {
    public:
        static std::shared_ptr<FontFace> load(const std::filesystem::path& directory, const BitmapFace& source, bool big, const FontEngine& engine);
    };
}
