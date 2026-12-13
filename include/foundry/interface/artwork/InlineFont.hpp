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
    // A copy of one of the game's fonts, in the game's memory, for one text that shows the
    // prompts' artwork: the artwork's characters drawn from a second page of the font's
    // texture, at U 1 and on, which the batch that draws them binds to the atlas; each as
    // wide as the font's W, or as its last glyph where a pickup's line is laid out. The
    // game keeps it while it draws, and it is made again for the next text.
    class FOUNDRY_API InlineFont
    {
    public:
        // A line of text as the pickups' layout takes it.
        struct Run
        {
            GPointer<black::Font> Face;
            GPointer<const char16_t> String;
            std::uint8_t Alignment;
            std::uint8_t Filter;
            std::uint16_t Limit;
        };

        // Whether text shows any of the artwork.
        static bool ContainsArt(std::u16string_view text) noexcept;

        // The image a glyph at uv shows, or -1 for the font's own.
        static std::int32_t Image(const SpriteRect& uv) noexcept;

        // Makes the copy of source for shownText: false where the game's memory has no room.
        bool Prepare(GPointer<const black::Font> source, std::u16string_view shownText, bool pickup);

        GPointer<black::Font> GetFace() const noexcept;
        GPointer<Run> GetRun() const noexcept;

    private:
        struct Storage
        {
            black::Font Face;
            Run Layout;
        };

        GPointer<Storage> block;
        std::size_t capacity = 0;
        // The characters text shows and a space, which the game's word wrap measures, in
        // the order of the font's buckets.
        std::vector<char16_t> codes;
        std::u16string text;
    };
}
