#include "LetterSpacing.hpp"
#include "core/game/GameFonts.hpp"
#include <algorithm>
#include <span>

namespace retail
{
    namespace
    {
        float sideBearing(std::vector<float>& edges, float inkEdge)
        {
            constexpr float flatBearing = .75f;
            if (edges.empty())
                return flatBearing;
            // Use the outer third of the row edges so open bowls and accent marks
            // do not pull a neighbor into the body of the letter.
            auto edge = edges.begin() + edges.size() / 3;
            std::nth_element(edges.begin(), edge, edges.end());
            return std::clamp(flatBearing - (*edge - inkEdge), .0625f, flatBearing);
        }

        template <typename Iterator>
        float rowEdge(Iterator first, Iterator edge)
        {
            const float previous = edge == first ? 0.f : (edge - 1)->A;
            return static_cast<float>(edge - first) - .5f + (127.5f - previous) / (edge->A - previous);
        }
    }

    void LetterSpacing::add(LetterTarget target, const fonts::BitmapFace& face, fonts::GlyphCell cell, float inkLeft, float inkRight)
    {
        std::vector<float> leftEdges, rightEdges;
        leftEdges.reserve(cell.H);
        rightEdges.reserve(cell.H);
        const auto visible = [](const fonts::BitmapPixel& pixel)
        {
            return pixel.A >= 128;
        };
        for (int y = cell.Y; y < cell.Y + cell.H; ++y)
        {
            const auto row = std::span(face.Pixels).subspan(y * face.Width + cell.X, cell.W);
            const auto first = std::find_if(row.begin(), row.end(), visible);
            if (first == row.end())
                continue;
            leftEdges.push_back(rowEdge(row.begin(), first));
            rightEdges.push_back(rowEdge(row.rbegin(), std::find_if(row.rbegin(), row.rend(), visible)));
        }
        const float left = sideBearing(leftEdges, inkLeft);
        const float right = sideBearing(rightEdges, cell.W - inkRight);
        m_Letters.push_back({ target, (left - inkLeft) / face.Width, (inkRight - inkLeft + left + right) / face.Width });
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
