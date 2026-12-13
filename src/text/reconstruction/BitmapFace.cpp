#include <algorithm>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    float BitmapFace::GetBaseline() const
    {
        std::vector<float> bottoms;
        for (auto& [code, glyph] : Glyphs)
            if (code >= 'A' && code <= 'Z' && glyph.Cell.H)
                bottoms.push_back(glyph.Top * ScaleY + glyph.Cell.H * ScaleY / Height);
        if (bottoms.empty())
            return LineSpacing;
        const auto mid = bottoms.begin() + bottoms.size() / 2;
        std::nth_element(bottoms.begin(), mid, bottoms.end());
        return *mid;
    }
}
