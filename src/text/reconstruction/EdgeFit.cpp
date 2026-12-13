#include <algorithm>
#include <cmath>
#include <foundry/text/reconstruction/EdgeFit.hpp>
#include <numbers>

namespace foundry::text
{
    namespace
    {
        constexpr double AlphaStep = 1. / 15.; ///< One normalized step of the source four-bit alpha channel.

        /// Projection of a square texel onto an edge normal with a trapezoidal area distribution.
        struct Projection
        {
            double X,   ///< Horizontal normal component.
                Y,      ///< Vertical normal component.
                Extent, ///< Half-width of the projection.
                Flat,   ///< Half-width of its flat center.
                Major,  ///< Larger absolute normal component.
                Minor;  ///< Smaller absolute normal component.

            /// Precomputes the limits of the rectangular center and triangular tails.
            ///
            /// @param angle Angle of the normal in radians.
            explicit Projection(double angle) :
                X(std::cos(angle)),
                Y(std::sin(angle)),
                Extent((std::abs(X) + std::abs(Y)) * .5),
                Flat(std::abs(std::abs(X) - std::abs(Y)) * .5),
                Major(Extent + Flat),
                Minor(Extent - Flat)
            {
            }

            /// Integrates the projected area up to a threshold.
            ///
            /// @param t Signed projection relative to the texel center.
            /// @return Fraction of the texel at or below the threshold.
            double Area(double t) const
            {
                const double a = std::abs(t);
                if (a >= Extent)
                    return t > 0 ? 1. : 0.;
                if (a <= Flat)
                    return .5 + t / Major;
                const double b = Extent - a, tail = b * b / (2 * Major * Minor);
                return t < 0 ? tail : 1 - tail;
            }

            /// Inverts the projected area distribution.
            ///
            /// @param p Requested area fraction.
            /// @return Projection threshold clipped to the texel extent.
            double Quantile(double p) const
            {
                if (p <= 0)
                    return -Extent;
                if (p >= 1)
                    return Extent;
                const double a = std::min(p, 1 - p), off = a < .5 * Minor / Major ? -Extent + std::sqrt(2 * Major * Minor * a) : (a - .5) * Major;
                return p <= .5 ? off : -off;
            }
        };
    }

    double EdgeFit::Distance(double x, double y) const
    {
        if (Corner)
            return Polarity * std::min(x * NormalX - Lower, y * NormalY - Upper);
        const double v = x * NormalX + y * NormalY;
        return Polarity * std::min(v - Lower, Upper - v);
    }

    EdgeFit EdgeFit::Fit(const std::array<double, 9>& coverage)
    {
        EdgeFit best;
        for (int k = 0; k < 20; ++k)
        {
            Projection axis(k * std::numbers::pi / 20);
            std::array<double, 9> delta;
            for (int i = 0; i < 9; ++i) delta[i] = (i % 3 - 1) * axis.X + (i / 3 - 1) * axis.Y;
            for (int sign : { 1, -1 })
            {
                double a = sign > 0 ? coverage[4] : 1 - coverage[4];
                auto considerStrip = [&](double lower, double upper, double complexity)
                {
                    double error = complexity;
                    for (int i = 0; i < 9; ++i)
                    {
                        double m = axis.Area(upper - delta[i]) - axis.Area(lower - delta[i]);
                        double d = std::abs((sign == 1 ? m : 1 - m) - coverage[i]);
                        // Each alpha step bounds source coverage to an interval.
                        d = std::max(0., d - .5 * AlphaStep);
                        error += d * d * ((i % 2) ? 2. : 1.);
                        if (error >= best.Error)
                            return;
                    }
                    best = { axis.X, axis.Y, lower, upper, error, sign };
                };
                const double lowerEdge = axis.Quantile(1 - a), upperEdge = axis.Quantile(a);
                const double unbounded = std::numeric_limits<double>::infinity();
                // Include the half-plane as the limiting case of each interval.
                considerStrip(-unbounded, upperEdge, 0);
                considerStrip(lowerEdge, unbounded, 0);
                for (double width : { .25, .5, .75, 1., 1.25, 1.5, 1.75 })
                {
                    considerStrip(-axis.Extent - width, upperEdge, .003);
                    considerStrip(lowerEdge, axis.Extent + width, .003);
                }
                for (int j = 0; j <= 8; ++j)
                {
                    double p = (1 - a) * j / 8;
                    const double first = axis.Quantile(p), last = axis.Quantile(p + a);
                    considerStrip(first, last, .006 + .014 * (first + last) * (first + last));
                }
            }
        }
        // A square corner has separable coverage along its two axes. Accept it only
        // when every neighboring texel agrees within the source precision.
        for (int sign : { 1, -1 })
            for (int xx : { 1, -1 })
                for (int yy : { 1, -1 })
                {
                    double a = sign == 1 ? coverage[4] : 1 - coverage[4];
                    auto fitCorner = [&](double coverX, double coverY)
                    {
                        double err = .003, worst = 0;
                        for (int i = 0; i < 9; ++i)
                        {
                            double cx = std::clamp(coverX + xx * (i % 3 - 1), 0., 1.);
                            double cy = std::clamp(coverY + yy * (i / 3 - 1), 0., 1.);
                            double diff = std::max(0., std::abs((sign == 1 ? cx * cy : 1 - cx * cy) - coverage[i]) - .5 * AlphaStep);
                            worst = std::max(worst, diff);
                            err += diff * diff * (i % 2 ? 2 : 1);
                        }
                        if (worst <= .5 * AlphaStep && err < best.Error)
                            best = { double(xx), double(yy), .5 - coverX, .5 - coverY, err, sign, true };
                    };
                    for (int k = 0; k <= 12; ++k)
                    {
                        double q = a + (1 - a) * k / 12;
                        fitCorner(q, a / q);
                    }
                    for (double extend : { .25, .5, .75, 1. })
                    {
                        fitCorner(1 + extend, a);
                        fitCorner(a, 1 + extend);
                    }
                }
        return best;
    }
}
