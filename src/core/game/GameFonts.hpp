#pragma once
#include <array>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>
#include <string_view>

namespace retail
{
    // US image. Font lookup at 0x13CD0 searches the two slots and falls back to the first.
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
        const Glyph* glyph(std::uint16_t code) const;
    };

    static_assert(sizeof(Glyph) == 40 && offsetof(Glyph, Code) == 28);
    static_assert(sizeof(Texture) == 20 && offsetof(Font, Buckets) == 32);

    struct GameFonts
    {
        static constexpr std::string_view ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
        static const blackout::GPointer<blackout::GPointer<GameFonts>> Current;
        blackout::Padding<0x2107c> BeforeFonts;
        std::array<blackout::GPointer<Font>, 2> Fonts;
        blackout::GPointer<Font> menuFont() const;
    };

    inline constexpr blackout::GPointer<blackout::GPointer<GameFonts>> GameFonts::Current{ 0x2d45f0 };
    static_assert(offsetof(GameFonts, Fonts) == 0x2107c);
}
