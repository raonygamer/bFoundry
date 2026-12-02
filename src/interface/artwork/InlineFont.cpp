#include "InlineFont.hpp"
#include <algorithm>

namespace presentation
{
    InlineFont::~InlineFont()
    {
        blackout::GAllocator::free(m_Block);
    }

    bool InlineFont::containsArt(std::u16string_view text)
    {
        return std::ranges::any_of(text, [](char16_t code)
        {
            return unsigned(code - PromptAtlas::First) < PromptAtlas::Count;
        });
    }

    int InlineFont::image(const SpriteRect& uv)
    {
        if (!(uv.Left >= 1.f && uv.Left < 2.f && uv.Top >= 0.f && uv.Top < 1.f))
            return -1;
        const float x = (uv.Left - 1.f) * PromptAtlas::Grid, y = uv.Top * PromptAtlas::Grid;
        const unsigned col = unsigned(x), row = unsigned(y), id = row * PromptAtlas::Grid + col;
        return float(col) == x && float(row) == y && id < PromptAtlas::Count ? static_cast<int>(id) : -1;
    }

    InlineFont::Font InlineFont::face() const
    {
        return Font(m_Block.address());
    }

    blackout::GPointer<InlineFont::Run> InlineFont::run() const
    {
        return blackout::GPointer<Run>(m_Block.address() + offsetof(Storage, Layout));
    }

    bool InlineFont::prepare(Font source, std::u16string_view text, bool pickup)
    {
        if (!source || !source->Last)
            return false;
        if (m_Text != text)
        {
            m_Text = text;
            m_Codes.assign(text.begin(), text.end());
            // The original word-wrap routines also measure spaces.
            m_Codes.push_back(u' ');
            std::ranges::sort(m_Codes, {}, [](char16_t c)
            {
                return (unsigned(c & 127) << 16) | c;
            });
            m_Codes.erase(std::unique(m_Codes.begin(), m_Codes.end()), m_Codes.end());
        }
        const auto needed = sizeof(Storage) + (m_Codes.size() + 1) * sizeof(retail::Glyph);
        if (needed > m_Capacity)
        {
            const auto bytes = std::max<std::size_t>(needed, 2048);
            auto resized = m_Block ? blackout::GAllocator::reallocate(blackout::GPointer<void>(m_Block), bytes) : blackout::GAllocator::allocate(bytes);
            if (!resized)
                return false;
            m_Block = blackout::GPointer<Storage>(resized.address());
            m_Capacity = bytes;
        }
        auto& font = m_Block->Face;
        font = *source;
        blackout::GPointer<retail::Glyph> entries(m_Block.address() + sizeof(Storage));
        font.Last = entries + m_Codes.size();
        *font.Last = *source->Last;
        font.Buckets.fill(font.Last);
        const auto reference = pickup ? source->Last.resolve() : source->glyph(u'W');
        for (std::size_t i = 0; i < m_Codes.size(); ++i)
        {
            const auto code = m_Codes[i];
            const unsigned image = unsigned(code - PromptAtlas::First);
            auto& glyph = entries[i];
            glyph = image < PromptAtlas::Count ? *reference : *source->glyph(code);
            glyph.Code = code;
            if (image < PromptAtlas::Count)
            {
                glyph.U = 1.f + float(image % PromptAtlas::Grid) / PromptAtlas::Grid;
                glyph.V = float(image / PromptAtlas::Grid) / PromptAtlas::Grid;
            }
            auto& bucket = font.Buckets[code & 127];
            if (bucket == font.Last)
                bucket = entries + i;
        }
        return true;
    }
}
