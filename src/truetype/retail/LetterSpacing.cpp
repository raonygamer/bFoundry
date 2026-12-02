#include "LetterSpacing.hpp"
#include "core/game/GameFonts.hpp"

namespace retail
{
    void LetterSpacing::add(LetterTarget target, float left, float right, int sourceWidth, int renderWidth)
    {
        // Each adjacent letter contributes half an authored texel on its ink edge.
        m_Letters.push_back({ target, .5f / sourceWidth - float(left) / renderWidth, 1.f / sourceWidth + float(right - left) / renderWidth });
    }

    void LetterSpacing::setEnabled(const blackout::ModAPI& api, const Font& font, bool enabled)
    {
        if (m_Enabled == enabled || font.Last != m_TableEnd)
            return;
        m_Enabled = enabled;
        for (auto& letter : m_Letters)
        {
            const auto& target = letter.Target;
            if (letter.Applied == enabled || font.Buckets[target.Code & 127] != target.Bucket)
                continue;
            Glyph current{};
            if (!api.readGuest(target.Address.address(), &current, sizeof(current)) || current.Code != target.Code)
                continue;
            const auto left = enabled ? target.OriginalLeft : letter.Left;
            const auto advance = enabled ? target.OriginalAdvance : letter.Advance;
            if (current.Left == left && current.Advance == advance)
            {
                target.Address->Left = enabled ? letter.Left : target.OriginalLeft;
                target.Address->Advance = enabled ? letter.Advance : target.OriginalAdvance;
                letter.Applied = enabled;
            }
            else if (!enabled)
                letter.Applied = false;
        }
    }
}
