#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <foundry/ui/MenuFont.hpp>

#include <vector>

namespace foundry::text
{
    /// A letter of a font, as the game's glyph table has it.
    struct FOUNDRY_API LetterTarget
    {
        GPointer<black::FontGlyph> Address; ///< Guest glyph to update if its identity still matches.
        /// Its bucket's first glyph, which tells whether the table is still the one read.
        GPointer<const black::FontGlyph> Bucket;
        std::uint16_t Code = 0;       ///< Character ID checked before writing.
        float OriginalLeft = 0.0f;    ///< Original horizontal bearing in normalized texture units.
        float OriginalAdvance = 0.0f; ///< Original pen step in normalized texture units.
    };

    /// Applies GLYPH SPACING by measuring visible letter edges across the bitmap and adjusting side bearings.
    ///
    /// @note Write or restore the game's glyph table only on the title thread.
    class FOUNDRY_API LetterSpacing
    {
    public:
        /// Records the table identity for later spacing edits.
        ///
        /// @param glyphTableEnd End pointer captured from the game's font.
        explicit LetterSpacing(GPointer<const black::FontGlyph> glyphTableEnd) :
            tableEnd(glyphTableEnd)
        {
        }

        /// Derives adjusted bearings and advance for one letter.
        ///
        /// @param target Captured guest address, identity and original metrics.
        /// @param face Decoded bitmap containing the glyph.
        /// @param cell Rectangle used to sample row edges.
        /// @param inkLeft Left ink edge in texels relative to the cell.
        /// @param inkRight Right ink edge in texels relative to the cell.
        void Add(LetterTarget target, const BitmapFace& face, GlyphCell cell, float inkLeft, float inkRight);
        /// Applies or restores metrics only where table identity and previous values still match.
        ///
        /// @param font Current title font.
        /// @param on True for optical spacing, false for original metrics.
        void SetEnabled(const black::Font& font, bool on);

    private:
        /// Original and adjusted metrics of a tracked glyph.
        struct Letter
        {
            LetterTarget Target;  ///< Captured location and values to restore.
            float Left = 0.0f;    ///< Adjusted bearing relative to the bitmap width.
            float Advance = 0.0f; ///< Adjusted horizontal step relative to the bitmap width.
            bool Applied = false; ///< Whether this glyph currently carries the adjusted values.
        };

        GPointer<const black::FontGlyph> tableEnd; ///< Original table boundary checked before dereferencing glyphs.
        std::vector<Letter> letters;               ///< Pending and applied adjustments for this font.
        bool enabled = false;                      ///< Last requested state for the matching table.
    };
}
