#include <foundry/interface/artwork/InlineFont.hpp>

#include <foundry/GAllocator.hpp>

#include <algorithm>
#include <cstddef>

namespace foundry::interface
{
    /// Allocation policy for transient copies of game fonts.
    namespace
    {
        /// The least a font's copy takes, to grow it rarely.
        constexpr std::size_t LeastBytes = 2048;
    }

    bool InlineFont::ContainsArt(std::u16string_view text) noexcept
    {
        return std::ranges::any_of(text, [](char16_t code)
        {
            return static_cast<std::uint32_t>(code - PromptAtlas::First) < PromptAtlas::Count;
        });
    }

    std::int32_t InlineFont::Image(const SpriteRect& uv) noexcept
    {
        if (!(uv.Left >= 1.f && uv.Left < 2.f && uv.Top >= 0.f && uv.Top < 1.f))
        {
            return -1;
        }
        const float x = (uv.Left - 1.f) * PromptAtlas::Grid;
        const float y = uv.Top * PromptAtlas::Grid;
        const auto column = static_cast<std::uint32_t>(x);
        const auto row = static_cast<std::uint32_t>(y);
        const std::uint32_t index = row * PromptAtlas::Grid + column;
        return static_cast<float>(column) == x && static_cast<float>(row) == y && index < PromptAtlas::Count ? static_cast<std::int32_t>(index) : -1;
    }

    GPointer<black::Font> InlineFont::GetFace() const noexcept
    {
        return GPointer<black::Font>(block.GetAddress() + offsetof(Storage, Face));
    }

    GPointer<InlineFont::Run> InlineFont::GetRun() const noexcept
    {
        return GPointer<Run>(block.GetAddress() + offsetof(Storage, Layout));
    }

    bool InlineFont::Prepare(GPointer<const black::Font> source, std::u16string_view shownText, bool pickup)
    {
        if (!source || !source->Last)
        {
            return false;
        }
        if (text != shownText)
        {
            text = shownText;
            codes.assign(shownText.begin(), shownText.end());
            codes.push_back(u' ');
            std::ranges::sort(codes, {}, [](char16_t code)
            {
                return (static_cast<std::uint32_t>(code & 127) << 16) | code;
            });
            const auto [first, last] = std::ranges::unique(codes);
            codes.erase(first, last);
        }
        const std::size_t needed = sizeof(Storage) + (codes.size() + 1) * sizeof(black::FontGlyph);
        if (needed > capacity)
        {
            const auto bytes = static_cast<std::uint32_t>(std::max(needed, LeastBytes));
            const GPointer<std::uint8_t> resized = block ? GAllocator::Reallocate(block.As<std::uint8_t>(), bytes) : GAllocator::Allocate<std::uint8_t>(bytes);
            if (!resized)
            {
                return false;
            }
            block = resized.As<Storage>();
            capacity = bytes;
        }
        black::Font& font = block->Face;
        font = *source;
        const GPointer<black::FontGlyph> entries(block.GetAddress() + sizeof(Storage));
        const GPointer<black::FontGlyph> last = entries + static_cast<std::ptrdiff_t>(codes.size());
        *last = *source->Last;
        font.Last = last;
        font.Buckets.fill(last);
        const black::FontGlyph reference = pickup ? *source->Last : *source->Glyph(u'W');
        for (std::size_t index = 0; index < codes.size(); ++index)
        {
            const char16_t code = codes[index];
            const auto image = static_cast<std::uint32_t>(code - PromptAtlas::First);
            black::FontGlyph& glyph = entries[static_cast<std::ptrdiff_t>(index)];
            glyph = image < PromptAtlas::Count ? reference : *source->Glyph(code);
            glyph.Code = code;
            if (image < PromptAtlas::Count)
            {
                glyph.U = 1.f + static_cast<float>(image % PromptAtlas::Grid) / PromptAtlas::Grid;
                glyph.V = static_cast<float>(image / PromptAtlas::Grid) / PromptAtlas::Grid;
            }
            GPointer<const black::FontGlyph>& bucket = font.Buckets[code & 127];
            if (bucket == last)
            {
                bucket = entries + static_cast<std::ptrdiff_t>(index);
            }
        }
        return true;
    }
}
