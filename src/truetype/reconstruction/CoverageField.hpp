#pragma once
#include "BitmapFace.hpp"

namespace fonts
{
    class CoverageField
    {
    public:
        CoverageField(const BitmapFace& face, GlyphCell cell);
        float sample(double x, double y) const;

    private:
        int m_Width, m_Height;
        std::vector<float> m_Values;
    };
}
