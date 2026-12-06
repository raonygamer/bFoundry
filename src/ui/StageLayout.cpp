#include <blackout/ui/StageLayout.hpp>

#include <blackout/ui/ClipGeometry.hpp>

#include <algorithm>
#include <bit>
#include <cmath>

namespace blackout::ui
{
    void StageLayout::place(GPointer<apt::CIH> clip, float x, float y, float scale) const
    {
        if (!clip)
        {
            return;
        }
        copyColour(clip, m_Anchor, m_Leaving);
        placeOnStage(clip, x, y, scale);
        if (m_Selector && clip == m_Focused)
        {
            placeOnStage(m_Selector, x, y, scale);
        }
    }

    void StageLayout::cover(GPointer<apt::CIH> clip, const apt::Bounds& bounds, float width, float height, float centreX, float centreY) const
    {
        if (!clip || !bounds.valid())
        {
            return;
        }
        const float scale = std::max(width / (bounds.Right - bounds.Left), height / (bounds.Bottom - bounds.Top));
        placeOnStage(clip, centreX - scale * (bounds.Left + bounds.Right) * .5f, centreY - scale * (bounds.Top + bounds.Bottom) * .5f, scale);
    }

    void StageLayout::placeOnStage(GPointer<apt::CIH> clip, float x, float y, float scale) noexcept
    {
        if (!clip)
        {
            return;
        }
        const apt::Matrix m = ClipGeometry::parentTransform(clip);
        const float determinant = m.A * m.D - m.B * m.C;
        if (std::abs(determinant) < .00001f)
        {
            return;
        }
        clip->Matrix = { m.D * scale / determinant, -m.B * scale / determinant, -m.C * scale / determinant, m.A * scale / determinant,
                         (m.D * (x - m.X) - m.C * (y - m.Y)) / determinant, (m.A * (y - m.Y) - m.B * (x - m.X)) / determinant };
    }

    void StageLayout::copyColour(GPointer<apt::CIH> clip, GPointer<const apt::CIH> source, bool copyAlpha) noexcept
    {
        if (!clip || !source)
        {
            return;
        }
        clip->CXForm = source->CXForm;
        if (!copyAlpha)
        {
            clip->CXForm.Words[0] = std::bit_cast<std::uint32_t>(1.f);
        }
    }

    void StageLayout::tint(GPointer<apt::CIH> clip, float red, float green, float blue) noexcept
    {
        if (!clip)
        {
            return;
        }
        clip->CXForm.Words[1] = std::bit_cast<std::uint32_t>(red);
        clip->CXForm.Words[2] = std::bit_cast<std::uint32_t>(green);
        clip->CXForm.Words[3] = std::bit_cast<std::uint32_t>(blue);
    }

    void StageLayout::fitSelection(ClipGeometry& geometry, GPointer<apt::CIH> selector, float left, float width)
    {
        for (GPointer<apt::CIH> part = selector ? selector->firstChild() : nullptr; part; part = part->Next)
        {
            if (part->depth() != 1)
            {
                part->setVisible(false);
                continue;
            }
            const apt::Bounds bounds = geometry.parentBounds(part);
            const float extent = bounds.Right - bounds.Left;
            if (extent <= 0.f || !std::isfinite(extent))
            {
                continue;
            }
            const float scale = width / extent;
            part->Matrix.A *= scale;
            part->Matrix.X = left + (part->Matrix.X - bounds.Left) * scale;
        }
    }
}
