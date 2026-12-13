#include <algorithm>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    namespace
    {
        constexpr double OpaqueThreshold = .95; ///< Cutoff between the two highest source alpha levels.

        /// Integrates a height clamped to the unit interval for exact area along a straight edge across a pixel
        /// column.
        ///
        /// @param y Height relative to the top of the pixel.
        /// @return Antiderivative equal to zero at the top of the pixel.
        double Integral(double y)
        {
            if (y <= 0)
                return 0;
            if (y >= 1)
                return y - .5;
            return .5 * y * y;
        }
    }

    PolygonCoverage::PolygonCoverage(const BitmapFace& face, GlyphCell cell) :
        width(cell.W + 2),
        height(cell.H + 2),
        target(width * height),
        work(target.size())
    {
        for (int y = 0; y < cell.H; ++y)
            for (int x = 0; x < cell.W; ++x) target[(y + 1) * width + x + 1] = face.Pixels[(cell.Y + y) * face.Width + cell.X + x].A / 255.;
    }

    void PolygonCoverage::Accumulate(const Ring& ring, Region region)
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
                    double t = std::abs(ya - yb) < 1e-9 ? std::clamp(ya - y, 0., 1.) : (Integral(yb - y) - Integral(ya - y)) / (yb - ya);
                    work[y * width + x] += span * t;
                }
            }
        }
    }

    PolygonCoverage::Error PolygonCoverage::Measure(const Polygons& paths)
    {
        std::ranges::fill(work, 0.);
        for (const auto& ring : paths) Accumulate(ring, { 0, 0, width, height });
        Error e;
        for (size_t i = 0; i < work.size(); ++i)
        {
            const double coverage = std::abs(work[i]);
            const double d = std::abs(coverage - target[i]);
            // Compare the near-solid silhouette between the two highest BC2 alpha levels.
            e.OpaqueErrors += (coverage >= OpaqueThreshold) != (target[i] >= OpaqueThreshold);
            e.Cost += d * d;
            e.Peak = std::max(e.Peak, d);
        }
        return e;
    }

    PolygonCoverage::Error PolygonCoverage::SetReference(const Polygons& paths)
    {
        referenceError = Measure(paths);
        reference = work;
        return referenceError;
    }

    PolygonCoverage::Error PolygonCoverage::MeasureChange(const Ring& change)
    {
        if (change.empty())
            return referenceError;
        Region area = { width, height, 0, 0 };
        for (auto vertex : change)
        {
            area.Left = std::min(area.Left, std::clamp(int(std::floor(vertex.X + 1)), 0, width));
            area.Right = std::max(area.Right, std::clamp(int(std::ceil(vertex.X + 1)), 0, width));
            area.Top = std::min(area.Top, std::clamp(int(std::floor(vertex.Y + 1)), 0, height));
            area.Bottom = std::max(area.Bottom, std::clamp(int(std::ceil(vertex.Y + 1)), 0, height));
        }
        for (int y = area.Top; y < area.Bottom; ++y)
            std::fill(work.begin() + y * width + area.Left, work.begin() + y * width + area.Right, 0.);
        Accumulate(change, area);
        auto error = referenceError;
        for (int y = area.Top; y < area.Bottom; ++y)
            for (int x = area.Left; x < area.Right; ++x)
            {
                auto i = y * width + x;
                const double prior = std::abs(reference[i]), current = std::abs(reference[i] + work[i]), wanted = target[i];
                const double a = prior - wanted, b = current - wanted;
                error.Cost += b * b - a * a;
                error.OpaqueErrors -= (prior >= OpaqueThreshold) != (wanted >= OpaqueThreshold);
                error.OpaqueErrors += (current >= OpaqueThreshold) != (wanted >= OpaqueThreshold);
                error.Peak = std::max(error.Peak, std::abs(b));
            }
        return error;
    }
}
