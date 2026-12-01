#include "GlyphGeometry.hpp"
#include "Outline.hpp"
#include <algorithm>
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
}

int main()
{
    testAperture();
    testRectangularCounter();
}
