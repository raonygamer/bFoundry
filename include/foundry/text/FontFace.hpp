#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace foundry::text
{
    struct FOUNDRY_API CurvePoint
    {
        float X = 0.0f;
        float Y = 0.0f;
    };

    // A quadratic Bézier segment of an outline, in Em units, y down.
    struct FOUNDRY_API Quadratic
    {
        CurvePoint Start;
        CurvePoint Control;
        CurvePoint End;
    };

    // A glyph's index and its ink's bounds, as fractions of the em, y down.
    struct FOUNDRY_API GlyphInk
    {
        std::uint16_t Index = 0;
        float Left = 0.0f;
        float Top = 0.0f;
        float Right = 0.0f;
        float Bottom = 0.0f;
    };

    // A TrueType face read with FreeType, from bytes it keeps. Used from one thread at a
    // time.
    class FOUNDRY_API FontFace
    {
    public:
        // The em the outlines are given in.
        static constexpr float Em = 2048.0f;

        ~FontFace();
        FontFace(const FontFace&) = delete;
        FontFace& operator=(const FontFace&) = delete;

        // The face in bytes, or none where FreeType cannot read it.
        static std::unique_ptr<FontFace> load(std::vector<std::uint8_t> bytes);

        // The glyph of a character with ink; false for none.
        bool glyph(char32_t character, GlyphInk& ink) const;
        // A glyph's outline as quadratic segments, each contour closed; false where it has
        // none.
        bool curves(std::uint16_t index, std::vector<Quadratic>& segments) const;

    private:
        struct Handles;

        explicit FontFace(std::vector<std::uint8_t> bytes);

        std::vector<std::uint8_t> m_Bytes;
        std::unique_ptr<Handles> m_Handles;
    };
}
