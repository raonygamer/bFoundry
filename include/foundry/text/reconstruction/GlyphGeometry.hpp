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
        bool contains(double x, double y) const;

    private:
        struct Texel
        {
            double Coverage = {};
            double Confidence = {};
            EdgeFit Edge;

            bool mixed() const
            {
                return Coverage > 0. && Coverage < 1.;
            }
        };

        CoverageField m_Coverage;
        int m_Stride;
        std::vector<Texel> m_Texels;
    };
}
