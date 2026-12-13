#include <foundry/text/LetterSpacing.hpp>

#include <algorithm>
#include <span>

namespace foundry::text
{
    namespace
    {
        /// Estimates optical spacing from the outer third of visible row edges.
        ///
        /// @param edges Distances from one cell side, reordered during selection.
        /// @param inkEdge Distance to the outline bound on the same side.
        /// @return Clamped bearing in texels or the flat bearing without visible rows.
        float SideBearing(std::vector<float>& edges, float inkEdge)
        {
            constexpr float FlatBearing = .75f;
            if (edges.empty())
                return FlatBearing;
            // Use the outer third of the row edges so open bowls and accent marks
            // do not pull a neighbor into the body of the letter.
            auto edge = edges.begin() + edges.size() / 3;
            std::nth_element(edges.begin(), edge, edges.end());
            return std::clamp(FlatBearing - (*edge - inkEdge), .0625f, FlatBearing);
        }

        /// Interpolates the half-opacity crossing at a visible row boundary.
        ///
        /// @tparam Iterator Random-access pixel iterator in either scan direction.
        /// @param first Beginning of the row in scan order.
        /// @param edge First pixel with alpha at least 128.
        /// @return Distance from the starting cell edge in texels.
        template <typename Iterator>
        float RowEdge(Iterator first, Iterator edge)
        {
            const float previous = edge == first ? 0.f : (edge - 1)->A;
            return static_cast<float>(edge - first) - .5f + (127.5f - previous) / (edge->A - previous);
        }
    }

    void LetterSpacing::Add(LetterTarget target, const BitmapFace& face, GlyphCell cell, float inkLeft, float inkRight)
    {
        std::vector<float> leftEdges, rightEdges;
        leftEdges.reserve(cell.H);
        rightEdges.reserve(cell.H);
        const auto visible = [](const BitmapPixel& pixel)
        {
            return pixel.A >= 128;
        };
        for (int y = cell.Y; y < cell.Y + cell.H; ++y)
        {
            const auto row = std::span(face.Pixels).subspan(y * face.Width + cell.X, cell.W);
            const auto first = std::find_if(row.begin(), row.end(), visible);
            if (first == row.end())
                continue;
            leftEdges.push_back(RowEdge(row.begin(), first));
            rightEdges.push_back(RowEdge(row.rbegin(), std::find_if(row.rbegin(), row.rend(), visible)));
        }
        const float left = SideBearing(leftEdges, inkLeft);
        const float right = SideBearing(rightEdges, cell.W - inkRight);
        letters.push_back({ target, (left - inkLeft) / face.Width, (inkRight - inkLeft + left + right) / face.Width });
    }

    void LetterSpacing::SetEnabled(const black::Font& font, bool on)
    {
        if (enabled == on || font.Last != tableEnd)
        {
            return;
        }
        enabled = on;
        for (Letter& letter : letters)
        {
            const LetterTarget& target = letter.Target;
            if (letter.Applied == on || font.Buckets[target.Code & 127] != target.Bucket)
            {
                continue;
            }
            black::FontGlyph& current = *target.Address;
            if (current.Code != target.Code)
            {
                continue;
            }
            // Written only over what was last written, so that a table the game changed
            // keeps its own.
            const float left = on ? target.OriginalLeft : letter.Left;
            const float advance = on ? target.OriginalAdvance : letter.Advance;
            if (current.Left == left && current.Advance == advance)
            {
                current.Left = on ? letter.Left : target.OriginalLeft;
                current.Advance = on ? letter.Advance : target.OriginalAdvance;
                letter.Applied = on;
            }
            else if (!on)
            {
                letter.Applied = false;
            }
        }
    }
}
