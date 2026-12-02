#include "GameFonts.hpp"

namespace retail
{
    const Glyph* Font::glyph(std::uint16_t code) const
    {
        if (!Last)
            return nullptr;
        auto entry = Buckets[code & 127];
        for (unsigned i = 0; entry && entry < Last && i < 256; ++i, ++entry)
        {
            if (entry->Code == code)
                return entry.resolve();
            if ((entry->Code & 127) != (code & 127))
                break;
        }
        return Last.resolve();
    }

    blackout::GPointer<Font> GameFonts::menuFont() const
    {
        return Fonts[1] ? Fonts[1] : Fonts[0];
    }
}
