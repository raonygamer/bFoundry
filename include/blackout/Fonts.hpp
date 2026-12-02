#pragma once
#include <blackout/ModAPI.hpp>

namespace blackout
{
    using FontClient = std::uint64_t;
    using FontID = std::uint64_t;
    using TextLayoutID = std::uint64_t;

    enum class TextAlign : std::uint32_t
    {
        Start,
        Center,
        End
    };

    struct TextLayoutOptions
    {
        FontID Font{};
        float Size{ 16 }, Width{}, Height{};
        float LetterSpacing{}, LineHeight{};
        TextAlign Horizontal{}, Vertical{};
        bool Wrap{};
        const char* Locale{ "en-US" };
        FontID Fallback{};
    };

    struct TextBounds
    {
        float Left{}, Top{}, Right{}, Bottom{};
    };

    struct TextMetrics
    {
        float Width{}, WidthWithTrailingSpace{}, Height{}, FirstBaseline{};
        std::uint32_t Lines{};
        TextBounds Ink;
    };

    struct FaceMetrics
    {
        std::uint16_t UnitsPerEM{}, Ascent{}, Descent{}, CapHeight{}, XHeight{}, Weight{};
        std::int16_t LineGap{};
        std::uint16_t Style{}, Stretch{};
    };

    struct GlyphMetrics
    {
        std::uint16_t Index{};
        float Advance{};
        TextBounds Ink;
    };

    // Logical units map into the game's letterboxed viewport. A zero reference
    // extent selects physical output pixels. Colour has R in the low byte.
    struct TextPaint
    {
        float ReferenceWidth{}, ReferenceHeight{};
        float XX{ 1 }, XY{}, YX{}, YY{ 1 }, X{}, Y{};
        std::uint32_t RGBA{ 0xffffffff };
        bool Clipped{};
        TextBounds Clip{};
    };

    struct Fonts
    {
        FontClient (*Attach)(const ModAPI&);
        FontID (*RegisterFile)(FontClient, const char* name, const char* path, std::uint32_t face);
        FontID (*RegisterAsset)(FontClient, const char* name, const char* relativePath, std::uint32_t face);
        FontID (*RegisterMemory)(FontClient, const char* name, const void* bytes, std::size_t size, std::uint32_t face);
        bool (*RemoveFont)(FontClient, FontID);
        FontID (*Find)(const char* scopedName);
        bool (*Describe)(FontID, FaceMetrics*);
        bool (*Glyph)(FontID, std::uint32_t unicode, float size, GlyphMetrics*);
        TextLayoutID (*Layout)(FontClient, const char* utf8, std::size_t bytes, const TextLayoutOptions&);
        bool (*Measure)(TextLayoutID, TextMetrics*);
        bool (*ReleaseLayout)(FontClient, TextLayoutID);
        bool (*Draw)(TextLayoutID, const TextPaint&);

        bool draw(TextLayoutID layout, const TextPaint& paint) const
        {
            return Draw(layout, paint);
        }

        FontClient attach(const ModAPI& api) const
        {
            return Attach(api);
        }

        FontID registerFile(FontClient client, const char* name, const char* path, std::uint32_t face = 0) const
        {
            return RegisterFile(client, name, path, face);
        }

        FontID registerAsset(FontClient client, const char* name, const char* path, std::uint32_t face = 0) const
        {
            return RegisterAsset(client, name, path, face);
        }

        FontID registerMemory(FontClient client, const char* name, const void* bytes, std::size_t size, std::uint32_t face = 0) const
        {
            return RegisterMemory(client, name, bytes, size, face);
        }

        bool removeFont(FontClient client, FontID font) const
        {
            return RemoveFont(client, font);
        }

        FontID find(const char* scopedName) const
        {
            return Find(scopedName);
        }

        bool describe(FontID font, FaceMetrics& result) const
        {
            return Describe(font, &result);
        }

        bool glyph(FontID font, std::uint32_t unicode, float size, GlyphMetrics& result) const
        {
            return Glyph(font, unicode, size, &result);
        }

        TextLayoutID layout(FontClient client, std::string_view utf8, const TextLayoutOptions& options) const
        {
            return Layout(client, utf8.data(), utf8.size(), options);
        }

        bool measure(TextLayoutID text, TextMetrics& result) const
        {
            return Measure(text, &result);
        }

        bool releaseLayout(FontClient client, TextLayoutID text) const
        {
            return ReleaseLayout(client, text);
        }
    };

    inline constexpr char FontsService[] = "text.fonts.1";
    inline constexpr char BigFont[] = "blackout-truetype:big";
    inline constexpr char SmallFont[] = "blackout-truetype:small";
}
