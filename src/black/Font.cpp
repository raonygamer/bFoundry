#include <foundry/black/Font.hpp>

namespace black
{
    GPointer<const FontGlyph> Font::glyph(std::uint16_t code) const noexcept
    {
        constexpr std::uint32_t MostInBucket = 1024;
        GPointer<const FontGlyph> entry = Buckets[code & 0x7F];
        for (std::uint32_t count = 0; entry && entry < Last && count < MostInBucket && (entry->Code & 0x7F) == (code & 0x7F); ++count, entry = entry + 1)
        {
            if (entry->Code == code)
            {
                return entry;
            }
        }
        return Last;
    }
}
