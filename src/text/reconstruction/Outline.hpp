#pragma once
#include "BitmapFace.hpp"
#include <optional>

namespace blackout::text
{
    struct OutlinePoint
    {
        double X = {}, Y = {};
        bool OnCurve = {};
    };

    using Contour = std::vector<OutlinePoint>;
    using Outline = std::vector<Contour>;

    class OutlineTracer
    {
    public:
        static std::optional<Outline> trace(const BitmapFace& face, GlyphCell cell);
    };
}
