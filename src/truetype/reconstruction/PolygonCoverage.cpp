#include "PolygonCoverage.hpp"
#include <algorithm>

namespace fonts
{
    namespace
    {
        // Exact integral of clamp(y, 0, 1) along a straight edge across a pixel column.
        double integral(double y)
        {
            if (y <= 0)
                return 0;
            if (y >= 1)
                return y - .5;
            return .5 * y * y;
        }
    }

    PolygonCoverage::PolygonCoverage(const BitmapFace& face, GlyphCell cell) :
        m_Width(cell.W + 2),
        m_Height(cell.H + 2),
        m_Target(m_Width * m_Height),
        m_Work(m_Target.size())
    {
        for (int y = 0; y < cell.H; ++y)
            for (int x = 0; x < cell.W; ++x) m_Target[(y + 1) * m_Width + x + 1] = face.Pixels[(cell.Y + y) * face.Width + cell.X + x].A / 255.;
    }

    PolygonCoverage::Error PolygonCoverage::measure(const Polygons& paths)
    {
        std::ranges::fill(m_Work, 0.);
        for (auto& ring : paths)
            for (size_t i = 0; i < ring.size(); ++i)
            {
                auto a = ring[i] + PolygonVertex{ 1, 1 }, b = ring[(i + 1) % ring.size()] + PolygonVertex{ 1, 1 };
                double dx = b.X - a.X;
                if (std::abs(dx) < 1e-9)
                    continue;
                double slope = (b.Y - a.Y) / dx;
                const auto low = std::min(a.X, b.X), high = std::max(a.X, b.X);
                for (int x = std::max(0, int(std::floor(low))); x < std::min(m_Width, int(std::ceil(high))); ++x)
                {
                    const double left = std::max(double(x), low), right = std::min(double(x + 1), high), span = std::copysign(right - left, dx);
                    const auto ya = a.Y + (left - a.X) * slope, yb = a.Y + (right - a.X) * slope;
                    for (int y = 0; y < m_Height && y < std::max(ya, yb); ++y)
                    {
                        double t = std::abs(ya - yb) < 1e-9 ? std::clamp(ya - y, 0., 1.) : (integral(yb - y) - integral(ya - y)) / (yb - ya);
                        m_Work[y * m_Width + x] += span * t;
                    }
                }
            }
        Error e;
        for (size_t i = 0; i < m_Work.size(); ++i)
        {
            const double coverage = std::abs(m_Work[i]);
            const double d = std::abs(coverage - m_Target[i]);
            // Compare the near-solid silhouette between the two highest BC2 alpha levels.
            constexpr double opaque = .95;
            e.OpaqueErrors += (coverage >= opaque) != (m_Target[i] >= opaque);
            e.Cost += d * d;
            e.Peak = std::max(e.Peak, d);
        }
        return e;
    }
}
