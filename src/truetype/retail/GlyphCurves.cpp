#include "GlyphCurves.hpp"

namespace retail
{
    bool GlyphCurves::read(IDWriteFontFace& face, std::uint16_t index)
    {
        m_Segments.clear();
        m_Result = S_OK;
        const float advance = 0;
        return SUCCEEDED(face.GetGlyphRunOutline(Em, &index, &advance, nullptr, 1, FALSE, FALSE, this)) && SUCCEEDED(m_Result) && !m_Segments.empty();
    }

    void GlyphCurves::BeginFigure(D2D1_POINT_2F start, D2D1_FIGURE_BEGIN) noexcept
    {
        m_Current = m_Start = start;
    }

    void GlyphCurves::append(D2D1_POINT_2F control, D2D1_POINT_2F end)
    {
        if (SUCCEEDED(m_Result))
        {
            try
            {
                m_Segments.push_back({ m_Current, control, end });
            }
            catch (...)
            {
                m_Result = E_OUTOFMEMORY;
            }
        }
        m_Current = end;
    }

    void GlyphCurves::AddLines(const D2D1_POINT_2F* points, UINT32 count) noexcept
    {
        for (UINT32 i = 0; i < count; ++i)
            append({ (m_Current.x + points[i].x) * .5f, (m_Current.y + points[i].y) * .5f }, points[i]);
    }

    void GlyphCurves::AddBeziers(const D2D1_BEZIER_SEGMENT* curves, UINT32 count) noexcept
    {
        // DirectWrite degree-elevates the generated TrueType quadratics for its cubic sink.
        for (UINT32 i = 0; i < count; ++i)
        {
            const auto& c = curves[i];
            append({ (.75f * (c.point1.x + c.point2.x) - .25f * (m_Current.x + c.point3.x)), (.75f * (c.point1.y + c.point2.y) - .25f * (m_Current.y + c.point3.y)) }, c.point3);
        }
    }

    void GlyphCurves::EndFigure(D2D1_FIGURE_END end) noexcept
    {
        if (end == D2D1_FIGURE_END_CLOSED && (m_Current.x != m_Start.x || m_Current.y != m_Start.y))
            AddLines(&m_Start, 1);
    }
}
