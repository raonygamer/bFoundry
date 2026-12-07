#include <algorithm>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    namespace
    {
        constexpr double OpaqueThreshold = .95;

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

    void PolygonCoverage::accumulate(const Ring& ring, Region region)
    {
        for (size_t i = 0; i < ring.size(); ++i)
        {
            auto a = ring[i] + PolygonVertex{ 1, 1 }, b = ring[(i + 1) % ring.size()] + PolygonVertex{ 1, 1 };
            double dx = b.X - a.X;
            if (std::abs(dx) < 1e-9)
                continue;
            double slope = (b.Y - a.Y) / dx;
            const auto low = std::min(a.X, b.X), high = std::max(a.X, b.X);
            for (int x = std::max(region.Left, int(std::floor(low))); x < std::min(region.Right, int(std::ceil(high))); ++x)
            {
                const double left = std::max(double(x), low), right = std::min(double(x + 1), high), span = std::copysign(right - left, dx);
                const auto ya = a.Y + (left - a.X) * slope, yb = a.Y + (right - a.X) * slope;
                for (int y = region.Top; y < region.Bottom && y < std::max(ya, yb); ++y)
                {
                    double t = std::abs(ya - yb) < 1e-9 ? std::clamp(ya - y, 0., 1.) : (integral(yb - y) - integral(ya - y)) / (yb - ya);
                    m_Work[y * m_Width + x] += span * t;
                }
            }
        }
    }

    PolygonCoverage::Error PolygonCoverage::measure(const Polygons& paths)
    {
        std::ranges::fill(m_Work, 0.);
        for (const auto& ring : paths) accumulate(ring, { 0, 0, m_Width, m_Height });
        Error e;
        for (size_t i = 0; i < m_Work.size(); ++i)
        {
            const double coverage = std::abs(m_Work[i]);
            const double d = std::abs(coverage - m_Target[i]);
            // Compare the near-solid silhouette between the two highest BC2 alpha levels.
            e.OpaqueErrors += (coverage >= OpaqueThreshold) != (m_Target[i] >= OpaqueThreshold);
            e.Cost += d * d;
            e.Peak = std::max(e.Peak, d);
        }
        return e;
    }

    PolygonCoverage::Error PolygonCoverage::setReference(const Polygons& paths)
    {
        m_ReferenceError = measure(paths);
        m_Reference = m_Work;
        return m_ReferenceError;
    }

    PolygonCoverage::Error PolygonCoverage::measureChange(const Ring& change)
    {
        if (change.empty())
            return m_ReferenceError;
        Region area = { m_Width, m_Height, 0, 0 };
        for (auto vertex : change)
        {
            area.Left = std::min(area.Left, std::clamp(int(std::floor(vertex.X + 1)), 0, m_Width));
            area.Right = std::max(area.Right, std::clamp(int(std::ceil(vertex.X + 1)), 0, m_Width));
            area.Top = std::min(area.Top, std::clamp(int(std::floor(vertex.Y + 1)), 0, m_Height));
            area.Bottom = std::max(area.Bottom, std::clamp(int(std::ceil(vertex.Y + 1)), 0, m_Height));
        }
        for (int y = area.Top; y < area.Bottom; ++y)
            std::fill(m_Work.begin() + y * m_Width + area.Left, m_Work.begin() + y * m_Width + area.Right, 0.);
        accumulate(change, area);
        auto error = m_ReferenceError;
        for (int y = area.Top; y < area.Bottom; ++y)
            for (int x = area.Left; x < area.Right; ++x)
            {
                auto i = y * m_Width + x;
                const double prior = std::abs(m_Reference[i]), current = std::abs(m_Reference[i] + m_Work[i]), target = m_Target[i];
                const double a = prior - target, b = current - target;
                error.Cost += b * b - a * a;
                error.OpaqueErrors -= (prior >= OpaqueThreshold) != (target >= OpaqueThreshold);
                error.OpaqueErrors += (current >= OpaqueThreshold) != (target >= OpaqueThreshold);
                error.Peak = std::max(error.Peak, std::abs(b));
            }
        return error;
    }
}
