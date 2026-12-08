#include <foundry/interface/artwork/InlineFont.hpp>

#include <foundry/GAllocator.hpp>

#include <algorithm>
#include <cstddef>

namespace foundry::interface
{
    namespace
    {
        // The least a font's copy takes, to grow it rarely.
        constexpr std::size_t LeastBytes = 2048;
    }

    bool InlineFont::containsArt(std::u16string_view text) noexcept
    {
        return std::ranges::any_of(text, [](char16_t code)
        {
            return static_cast<std::uint32_t>(code - PromptAtlas::First) < PromptAtlas::Count;
        });
    }

    std::int32_t InlineFont::image(const SpriteRect& uv) noexcept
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

    GPointer<black::Font> InlineFont::face() const noexcept
    {
        return GPointer<black::Font>(m_Block.address() + offsetof(Storage, Face));
    }

    GPointer<InlineFont::Run> InlineFont::run() const noexcept
    {
        return GPointer<Run>(m_Block.address() + offsetof(Storage, Layout));
    }

    bool InlineFont::prepare(GPointer<const black::Font> source, std::u16string_view text, bool pickup)
    {
        if (!source || !source->Last)
        {
            return false;
        }
        if (m_Text != text)
        {
            m_Text = text;
            m_Codes.assign(text.begin(), text.end());
            m_Codes.push_back(u' ');
            std::ranges::sort(m_Codes, {}, [](char16_t code)
            {
                return (static_cast<std::uint32_t>(code & 127) << 16) | code;
            });
            const auto [first, last] = std::ranges::unique(m_Codes);
            m_Codes.erase(first, last);
        }
        const std::size_t needed = sizeof(Storage) + (m_Codes.size() + 1) * sizeof(black::FontGlyph);
        if (needed > m_Capacity)
        {
            const auto bytes = static_cast<std::uint32_t>(std::max(needed, LeastBytes));
            const GPointer<std::uint8_t> resized = m_Block ? GAllocator::reallocate(m_Block.as<std::uint8_t>(), bytes) : GAllocator::allocate<std::uint8_t>(bytes);
            if (!resized)
            {
                return false;
            }
            m_Block = resized.as<Storage>();
            m_Capacity = bytes;
        }
        black::Font& font = m_Block->Face;
        font = *source;
        const GPointer<black::FontGlyph> entries(m_Block.address() + sizeof(Storage));
        const GPointer<black::FontGlyph> last = entries + static_cast<std::ptrdiff_t>(m_Codes.size());
        *last = *source->Last;
        font.Last = last;
        font.Buckets.fill(last);
        const black::FontGlyph reference = pickup ? *source->Last : *source->glyph(u'W');
        for (std::size_t index = 0; index < m_Codes.size(); ++index)
        {
            const char16_t code = m_Codes[index];
            const auto image = static_cast<std::uint32_t>(code - PromptAtlas::First);
            black::FontGlyph& glyph = entries[static_cast<std::ptrdiff_t>(index)];
            glyph = image < PromptAtlas::Count ? reference : *source->glyph(code);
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
