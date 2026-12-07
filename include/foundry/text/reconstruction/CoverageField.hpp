#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    class FOUNDRY_API CoverageField
    {
    public:
        CoverageField(const BitmapFace& face, GlyphCell cell);
        float sample(double x, double y) const;

    private:
        int m_Width, m_Height;
        std::vector<float> m_Values;
    };
}
