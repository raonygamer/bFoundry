#include "GlyphGeometry.hpp"
#include "Outline.hpp"
#include "PolygonCoverage.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
    fonts::BitmapFace filledPlate()
    {
        fonts::BitmapFace face;
        face.Width = 12;
        face.Height = 9;
        face.Pixels.resize(face.Width * face.Height);
        for (int y = 1; y < 8; ++y)
            for (int x = 1; x < 11; ++x)
                face.Pixels[y * face.Width + x].A = 255;
        return face;
    }

    void testAperture()
    {
        auto face = filledPlate();
        const fonts::GlyphCell cell{ 0, 0, face.Width, face.Height };
        // A half-texel slit alternates between the two nearest BC2 alpha values.
        for (int x = 4; x < 11; ++x)
            face.Pixels[3 * face.Width + x].A = (x % 2) ? 119 : 136;
        const fonts::GlyphGeometry shape(face, cell);
        for (int x = 4; x <= 10; ++x)
            if (shape.contains(x, 3) || !shape.contains(x, 2) || !shape.contains(x, 4))
                throw std::runtime_error("Aperture interrupted");
        const auto outline = fonts::OutlineTracer::trace(face, cell);
        if (!outline || outline->size() != 1)
            throw std::runtime_error("Open aperture became a counter");
    }

    void testRectangularCounter()
    {
        auto face = filledPlate();
        for (int y = 3; y <= 5; ++y)
            for (int x = 4; x <= 7; ++x)
                face.Pixels[y * face.Width + x].A = 0;
        const auto outline = fonts::OutlineTracer::trace(face, { 0, 0, face.Width, face.Height });
        if (!outline || outline->size() != 2)
            throw std::runtime_error("Rectangular counter lost");
        for (const auto& contour : *outline)
            if (!std::ranges::all_of(contour, &fonts::OutlinePoint::OnCurve))
                throw std::runtime_error("Straight-sided counter gained curves");
    }

    void testRoundedRing()
    {
        fonts::BitmapFace face;
        face.Width = 11;
        face.Height = 13;
        face.Pixels.resize(face.Width * face.Height);
        auto roundedBox = [](double x, double y, double halfWidth, double halfHeight, double rx, double ry)
        {
            const double dx = halfWidth - std::abs(x), dy = halfHeight - std::abs(y);
            return dx >= 0 && dy >= 0 && (dx >= rx || dy >= ry || std::sqrt(dx / rx) + std::sqrt(dy / ry) >= 1.);
        };
        constexpr int samples = 32;
        for (int y = 0; y < face.Height; ++y)
            for (int x = 0; x < face.Width; ++x)
            {
                int covered = 0;
                for (int j = 0; j < samples; ++j)
                    for (int i = 0; i < samples; ++i)
                    {
                        const auto px = x + (i + .5) / samples - 5.5, py = y + (j + .5) / samples - 6.5;
                        covered += roundedBox(px, py, 4.7, 5.8, 3.6, 4.1) && !roundedBox(px, py, 1.8, 3.2, 1., 2.65);
                    }
                face.Pixels[y * face.Width + x].A = static_cast<std::uint8_t>(17 * std::lround(15. * covered / (samples * samples)));
            }
        auto& edge = face.Pixels[face.Width + 2].A;
        if (edge >= 17)
            edge -= 17;
        const auto outline = fonts::OutlineTracer::trace(face, { 0, 0, face.Width, face.Height });
        if (!outline || outline->size() != 2)
            throw std::runtime_error("Ring lost its counter");
        for (auto& contour : *outline)
        {
            if (std::ranges::count(contour, false, &fonts::OutlinePoint::OnCurve) != 4)
                throw std::runtime_error("Uneven bowl curvature");
            const auto [left, right] = std::ranges::minmax(contour, {}, &fonts::OutlinePoint::X);
            const auto [top, bottom] = std::ranges::minmax(contour, {}, &fonts::OutlinePoint::Y);
            for (auto p : contour)
            {
                auto mirror = [&](double x, double y)
                {
                    return std::ranges::any_of(contour, [&](auto q)
                    {
                        return q.OnCurve == p.OnCurve && std::hypot(x - q.X, y - q.Y) < .02;
                    });
                };
                if (!mirror(left.X + right.X - p.X, p.Y) || !mirror(p.X, top.Y + bottom.Y - p.Y))
                    throw std::runtime_error("A sampled edge disturbed a symmetric ring");
            }
        }
    }

    void testLocalCoverage()
    {
        auto face = filledPlate();
        fonts::PolygonCoverage metric(face, { 0, 0, face.Width, face.Height });
        fonts::Polygons paths{ { { 1, 1 }, { 11, 1 }, { 11, 8 }, { 1, 8 } }, { { 4, 3 }, { 4, 6 }, { 8, 6 }, { 8, 3 } } };
        const auto before = metric.setReference(paths);
        const auto old = paths.back()[1];
        const fonts::PolygonVertex replacement{ 3.65, 5.75 };
        const auto delta = metric.measureChange({ paths.back()[2], old, paths.back()[0], replacement });
        paths.back()[1] = replacement;
        const auto full = metric.measure(paths);
        if (std::abs(full.Cost - delta.Cost) > 1.e-9 || full.OpaqueErrors != delta.OpaqueErrors ||
            std::abs(delta.Peak - std::max(before.Peak, full.Peak)) > 1.e-9)
            throw std::runtime_error("Local counter change disagrees with full rasterization");
    }

    void testAcuteNotch(bool detachedAccent)
    {
        const int offset = detachedAccent ? 9 : 0;
        fonts::BitmapFace face;
        face.Width = 15;
        face.Height = 24 + offset;
        face.Pixels.resize(face.Width * face.Height);
        constexpr int samples = 32;
        for (int y = 0; y < face.Height; ++y)
            for (int x = 0; x < face.Width; ++x)
            {
                int covered = 0;
                for (int j = 0; j < samples; ++j)
                    for (int i = 0; i < samples; ++i)
                    {
                        const double px = x + (i + .5) / samples, py = y + (j + .5) / samples;
                        const double localY = py - offset;
                        const bool plate = px >= 1 && px < 14 && localY >= 1 && localY < 23;
                        const bool notch = px >= 6 && (px - 6) * 3 < localY - 12;
                        const double dx = px - 7.5, dy = py - 4.5;
                        covered += (plate && !notch) || (detachedAccent && dx * dx + dy * dy < 12.25);
                    }
                face.Pixels[y * face.Width + x].A = static_cast<std::uint8_t>(17 * std::lround(15. * covered / (samples * samples)));
            }

        const auto outline = fonts::OutlineTracer::trace(face, { 0, 0, face.Width, face.Height });
        if (!outline || outline->size() != (detachedAccent ? 2u : 1u))
            throw std::runtime_error("Notched plate lost a contour");
        const auto plate = std::ranges::find_if(*outline, [&](const fonts::Contour& contour)
        {
            return std::ranges::any_of(contour, [&](fonts::OutlinePoint p)
            {
                return std::hypot(p.X - 6, p.Y - offset - 12) < .15;
            });
        });
        if (plate == outline->end() || !std::ranges::all_of(*plate, &fonts::OutlinePoint::OnCurve))
            throw std::runtime_error("Acute notch lost its straight sides or tip");
        if (detachedAccent && std::ranges::all_of(plate == outline->begin() ? outline->back() : outline->front(), &fonts::OutlinePoint::OnCurve))
            throw std::runtime_error("Rounded accent lost its curves");
    }
}

int main()
{
    testAperture();
    testRectangularCounter();
    testRoundedRing();
    testLocalCoverage();
    testAcuteNotch(false);
    testAcuteNotch(true);
}
