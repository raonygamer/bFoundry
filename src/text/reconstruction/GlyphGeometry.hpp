#pragma once
#include "CoverageField.hpp"
#include "EdgeFit.hpp"

namespace blackout::text
{
    class GlyphGeometry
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
