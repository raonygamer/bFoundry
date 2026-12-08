#include <algorithm>
#include <cmath>
#include <foundry/text/reconstruction/CoverageField.hpp>

namespace foundry::text
{
    CoverageField::CoverageField(const BitmapFace& face, GlyphCell cell) :
        m_Width(cell.W + 2),
        m_Height(cell.H + 2),
        m_Values(m_Width * m_Height)
    {
        for (int y = 0; y < cell.H; ++y)
            for (int x = 0; x < cell.W; ++x)
                m_Values[(y + 1) * m_Width + x + 1] = face.Pixels[(cell.Y + y) * face.Width + cell.X + x].A / 255.f;
        const auto target = m_Values;
        auto refined = m_Values;
        // Fit the subpixel threshold to the area coverage recorded for each texel.
        constexpr int Samples = 4;
        for (unsigned pass = 0; pass < 4; ++pass)
        {
            for (int y = 0; y < cell.H; ++y)
            {
                for (int x = 0; x < cell.W; ++x)
                {
                    const auto index = (y + 1) * m_Width + x + 1;
                    float area = 0;
                    for (int sy = 0; sy < Samples; ++sy)
                        for (int sx = 0; sx < Samples; ++sx)
                        {
                            float value = sample(x + (sx + .5) / Samples - .5, y + (sy + .5) / Samples - .5);
                            area += std::clamp((value - .5f) * Samples + .5f, 0.f, 1.f);
                        }
                    refined[index] = std::clamp(m_Values[index] + .7f * (target[index] - area / (Samples * Samples)), -.5f, 1.5f);
                }
            }
            m_Values.swap(refined);
        }
    }

    float CoverageField::sample(double x, double y) const
    {
        x = std::clamp(x + 1, 0., double(m_Width - 1));
        y = std::clamp(y + 1, 0., double(m_Height - 1));
        int col = std::min(int(x), m_Width - 2), row = std::min(int(y), m_Height - 2);
        const auto* top = m_Values.data() + row * m_Width + col;
        float tx = static_cast<float>(x - col), ty = static_cast<float>(y - row);
        return std::lerp(std::lerp(top[0], top[1], tx), std::lerp(top[m_Width], top[m_Width + 1], tx), ty);
    }
}
