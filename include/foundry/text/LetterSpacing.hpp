#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <foundry/ui/MenuFont.hpp>

#include <vector>

namespace foundry::text
{
    // A letter of a font, as the game's glyph table has it.
    struct FOUNDRY_API LetterTarget
    {
        GPointer<black::FontGlyph> Address;
        // Its bucket's first glyph, which tells whether the table is still the one read.
        GPointer<const black::FontGlyph> Bucket;
        std::uint16_t Code = 0;
        float OriginalLeft = 0.0f;
        float OriginalAdvance = 0.0f;
    };

    // GLYPH SPACING: side bearings set from each letter's visible edges, across its height,
    // written into the game's glyph table while on and the game's own written back while
    // off. On the title's thread.
    class FOUNDRY_API LetterSpacing
    {
    public:
        explicit LetterSpacing(GPointer<const black::FontGlyph> tableEnd) :
            m_TableEnd(tableEnd)
        {
        }

        // A letter of cell in face, its outline's ink from inkLeft to inkRight in texels.
        void add(LetterTarget target, const BitmapFace& face, GlyphCell cell, float inkLeft, float inkRight);
        // Writes the letters' spacing, or the game's own, into font, where it is still the
        // font the letters were read from.
        void setEnabled(const black::Font& font, bool enabled);

    private:
        struct Letter
        {
            LetterTarget Target;
            float Left = 0.0f;
            float Advance = 0.0f;
            bool Applied = false;
        };

        GPointer<const black::FontGlyph> m_TableEnd;
        std::vector<Letter> m_Letters;
        bool m_Enabled = false;
    };
}
