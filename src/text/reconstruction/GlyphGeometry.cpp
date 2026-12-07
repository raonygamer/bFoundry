#include <algorithm>
#include <cmath>
#include <foundry/text/reconstruction/GlyphGeometry.hpp>

namespace foundry::text
{
    GlyphGeometry::GlyphGeometry(const BitmapFace& face, GlyphCell cell) :
        m_Coverage(face, cell),
        m_Stride(cell.W + 4),
        m_Texels(m_Stride * (cell.H + 4))
    {
        for (int y = 0; y < cell.H; ++y)
            for (int x = 0; x < cell.W; ++x)
                m_Texels[(y + 2) * m_Stride + x + 2].Coverage = face.Pixels[(cell.Y + y) * face.Width + cell.X + x].A / 255.;
        for (int y = 2; y < cell.H + 2; ++y)
            for (int x = 2; x < cell.W + 2; ++x)
            {
                auto& texel = m_Texels[y * m_Stride + x];
                if (!texel.mixed())
                    continue;
                std::array<double, 9> patch;
                for (int i = 0; i < 9; ++i) patch[i] = m_Texels[(y + i / 3 - 1) * m_Stride + x + i % 3 - 1].Coverage;
                texel.Edge = EdgeFit::fit(patch);
                texel.Confidence = std::exp(-texel.Edge.Error / .12);
            }
    }

    bool GlyphGeometry::contains(double x, double y) const
    {
        const double column = x + 2, row = y + 2;
        const int left = static_cast<int>(column), top = static_cast<int>(row);
        const Texel* nearest = &m_Texels[static_cast<int>(row + .5) * m_Stride + static_cast<int>(column + .5)];

        struct Sample
        {
            const EdgeFit* Edge;
            double Weight, Offset;
        };

        std::array<Sample, 4> samples = {};
        std::size_t count = 0;
        const Sample* strongest = nullptr;
        double ink = 0;
        bool mixed = false;
        for (int j = top; j <= top + 1; ++j)
            for (int i = left; i <= left + 1; ++i)
            {
                const auto& texel = m_Texels[j * m_Stride + i];
                if (!texel.mixed())
                    continue;
                mixed = true;
                const double dx = column - i, dy = row - j;
                const double kernel = (1. - std::abs(dx)) * (1. - std::abs(dy));
                const double weight = kernel * kernel * texel.Confidence;
                const auto& edge = texel.Edge;
                if (edge.Corner)
                {
                    ink += weight * std::clamp(2.2 * edge.distance(dx, dy), -.5, .5);
                    continue;
                }
                const auto& sample = samples[count++] = { &edge, weight, edge.NormalX * dx + edge.NormalY * dy };
                if (!strongest || weight > strongest->Weight)
                    strongest = &sample;
            }
        if (!mixed)
            return nearest->Coverage > .5;

        // Adjacent estimates of a thin strip must interpolate its two sides
        // independently. Averaging occupancy can close a subpixel aperture.
        double lower = 0, upper = 0, stripWeight = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& [edge, weight, offset] = samples[i];
            const auto& dominant = *strongest->Edge;
            const double alignment = dominant.NormalX * edge->NormalX + dominant.NormalY * edge->NormalY;
            double first = offset - edge->Lower, second = edge->Upper - offset;
            if (edge->Polarity == dominant.Polarity && edge->Upper - edge->Lower <= 1.6 && dominant.Upper - dominant.Lower <= 1.6 && std::abs(alignment) > .6 && std::abs(first - second) < 2.2)
            {
                if (alignment < 0)
                    std::swap(first, second);
                lower += weight * first;
                upper += weight * second;
                stripWeight += weight;
            }
            else
                ink += weight * std::clamp(edge->Polarity * 2.2 * std::min(first, second), -.5, .5);
        }
        if (stripWeight > 0)
            ink += std::clamp(2.2 * strongest->Edge->Polarity * std::min(lower, upper), -.5 * stripWeight, .5 * stripWeight);
        // The area estimate retains junctions that none of the edge models explains.
        return ink + .03 * (m_Coverage.sample(x, y) - .5) >= 0;
    }
}
