#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/CoverageField.hpp>
#include <foundry/text/reconstruction/EdgeFit.hpp>

namespace foundry::text
{
    class FOUNDRY_API GlyphGeometry
    {
    public:
        GlyphGeometry(const BitmapFace& face, GlyphCell cell);
        bool Contains(double x, double y) const;

    private:
        struct Texel
        {
            double Coverage = {};
            double Confidence = {};
            EdgeFit Edge;

            bool IsMixed() const
            {
                return Coverage > 0. && Coverage < 1.;
            }
        };

        CoverageField coverage;
        int stride;
        std::vector<Texel> texels;
    };
}
