#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    class FOUNDRY_API CoverageField
    {
    public:
        CoverageField(const BitmapFace& face, GlyphCell cell);
        float Sample(double x, double y) const;

    private:
        int width, height;
        std::vector<float> values;
    };
}
