#pragma once
#include "truetype/reconstruction/BitmapFace.hpp"
#include <blackout/GPointer.hpp>
#include <vector>

namespace retail
{
    struct Font;
    struct Glyph;

    struct LetterTarget
    {
        blackout::GPointer<Glyph> Address, Bucket;
        std::uint16_t Code;
        float OriginalLeft, OriginalAdvance;
    };

    class LetterSpacing
    {
    public:
        explicit LetterSpacing(blackout::GPointer<Glyph> tableEnd) :
            m_TableEnd(tableEnd)
        {
        }

        void add(LetterTarget target, const fonts::BitmapFace& face, fonts::GlyphCell cell, float inkLeft, float inkRight);
        void setEnabled(const blackout::ModAPI& api, const Font& font, bool enabled);

    private:
        struct Letter
        {
            LetterTarget Target;
            float Left, Advance;
            bool Applied{};
        };

        blackout::GPointer<Glyph> m_TableEnd;
        std::vector<Letter> m_Letters;
        bool m_Enabled{};
    };
}
