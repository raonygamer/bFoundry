#pragma once

#include <foundry/Export.hpp>

#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/ui/MenuFont.hpp>

#include <foundry/GPointer.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::interface
{
    /// A copy of one of the game's fonts, in the game's memory, for one text that shows the prompts' artwork: the
    /// artwork's characters drawn from a second page of the font's texture, at U 1 and on, which the batch that
    /// draws them binds to the atlas; each as wide as the font's W, or as its last glyph where a pickup's line is
    /// laid out. The game keeps it while it draws, and it is made again for the next text.
    class FOUNDRY_API InlineFont
    {
    public:
        /// A line of text as the pickups' layout takes it.
        struct Run
        {
            GPointer<black::Font> Face;      ///< Face to use while laying out the run.
            GPointer<const char16_t> String; ///< Terminated UTF-16 text in title memory.
            std::uint8_t Alignment;          ///< Alignment setting preserved when substituting a face.
            std::uint8_t Filter;             ///< Pickup filtering flag copied from the original run.
            std::uint16_t Limit;             ///< Layout limit copied from the original run.
        };

        /// Scans a text run for inline icon codes.
        ///
        /// @param text UTF-16 text about to be measured or drawn.
        /// @return True if any code belongs to the prompt atlas range.
        static bool ContainsArt(std::u16string_view text) noexcept;

        /// Decodes the second texture page used to mark a prompt glyph.
        ///
        /// @param uv Glyph texture rectangle as queued by the title.
        /// @return The zero-based index, or -1 for ordinary glyphs, non-cell origins and unused cells.
        static std::int32_t Image(const SpriteRect& uv) noexcept;

        /// Copies the source metrics and rebuilds buckets for the displayed characters and the space used by word
        /// wrap.
        ///
        /// @note A later preparation may overwrite or reallocate the returned face and run storage.
        /// @param source Game font to borrow while building the copy.
        /// @param shownText UTF-16 run determining the required glyphs.
        /// @param pickup Use fallback glyph metrics for pickup layout and W metrics otherwise.
        /// @return False if the source or fallback glyph is absent or the guest allocation fails.
        bool Prepare(GPointer<const black::Font> source, std::u16string_view shownText, bool pickup);

        /// Locates the current font copy after a successful Prepare.
        ///
        /// @return The face in the reusable guest block.
        GPointer<black::Font> GetFace() const noexcept;
        /// Locates the writable pickup scratch after a successful Prepare.
        ///
        /// @return Space for a Run beside the copied face, to fill before calling the game.
        GPointer<Run> GetRun() const noexcept;

    private:
        /// Fixed header preceding the copied glyphs in a guest allocation.
        struct Storage
        {
            black::Font Face; ///< Font with buckets pointing into the trailing glyph array.
            Run Layout;       ///< Working copy of a pickup run for the game's layout routine.
        };

        GPointer<Storage> block;  ///< Guest storage reused for successive preparations.
        std::size_t capacity = 0; ///< Allocated bytes including the header and glyph space.
        /// The characters text shows and a space, which the game's word wrap measures, in the order of the font's
        /// buckets.
        std::vector<char16_t> codes;
        std::u16string text; ///< Last text whose distinct glyph codes were sorted.
    };
}
