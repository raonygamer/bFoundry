#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>
#include <optional>

namespace foundry::text
{
    struct FOUNDRY_API OutlinePoint
    {
        double X = {}, Y = {};
        bool OnCurve = {};
    };

    using Contour = std::vector<OutlinePoint>;
    using Outline = std::vector<Contour>;

    class FOUNDRY_API OutlineTracer
    {
    public:
        static std::optional<Outline> trace(const BitmapFace& face, GlyphCell cell);
    };
}
