#pragma once
#include "fonts/FontEngine.hpp"
#include <array>
#include <blackout/GPointer.hpp>
#include <blackout/GuestGraphicsMemory.hpp>
#include <map>
#include <optional>
#include <vector>

namespace retail
{
    struct Glyph
    {
        float U, V, Width, Height, Left, Top, Advance;
        std::uint16_t Code, Reserved;
        std::uint32_t Spaced, Unknown;
    };
    struct Texture
    {
        std::uint32_t Common, Data, Lock, Format, Size;
    };
    struct Font
    {
        std::uint32_t Unknown;
        blackout::GPointer<Texture> Material;
        float ScaleX, ScaleY, Spacing, LineSpacing;
        std::uint32_t Reserved;
        blackout::GPointer<Glyph> Last;
        std::array<blackout::GPointer<Glyph>, 128> Buckets;
    };
    static_assert(sizeof(Glyph) == 40 && offsetof(Glyph, Code) == 28);
    static_assert(sizeof(Texture) == 20 && offsetof(Font, Buckets) == 32);

    struct GlyphCell
    {
        int X, Y, W, H;
        auto operator<=>(const GlyphCell&) const = default;
    };
    struct FontSource
    {
        Texture Descriptor;
        int Width, Height;
        std::map<GlyphCell, std::uint16_t> Cells;
        std::vector<std::uint8_t> BC2;
        static std::optional<FontSource> capture(const Font& font, const blackout::GuestGraphicsMemory& memory);
    };
    class FontAtlas
    {
    public:
        FontAtlas(const FontAtlas&) = delete;
        ~FontAtlas();
        static std::unique_ptr<FontAtlas> create(const blackout::GuestGraphicsMemory& memory, const FontSource& source, const fonts::FontFace& face, IDWriteFactory2& factory, unsigned scale);
        std::uint32_t publish()
        {
            m_Published = true;
            return m_Address;
        }

    private:
        explicit FontAtlas(const blackout::GuestGraphicsMemory& memory) :
            m_Memory(memory)
        {
        }
        const blackout::GuestGraphicsMemory& m_Memory;
        std::uint32_t m_Address{};
        bool m_Published{};
    };
}
