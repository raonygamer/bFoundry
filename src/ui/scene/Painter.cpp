#include <foundry/ui/scene/Painter.hpp>

#include <foundry/ui/scene/DrawList.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/scene/ButtonGlyphs.hpp>

#include <algorithm>
#include <array>

namespace foundry::ui::scene
{
    Painter::Painter(DrawList& list, interface::GameCanvas& canvas, const ButtonGlyphs* glyphs) noexcept :
        m_List(list),
        m_Canvas(canvas),
        m_Glyphs(glyphs)
    {
    }

    Colour Painter::shown(Colour colour) const noexcept
    {
        return faded(m_ColourTransform.apply(tinted(colour, m_Tint)), m_Opacity);
    }

    void Painter::pushClip(const Rect& box)
    {
        const std::array<Point, 4> corners = { m_Transform.apply(box.origin()), m_Transform.apply({ box.X + box.Width, box.Y }), m_Transform.apply({ box.X, box.Y + box.Height }), m_Transform.apply({ box.X + box.Width, box.Y + box.Height }) };
        Point low = corners[0];
        Point high = corners[0];
        for (const Point& corner : corners)
        {
            low = { std::min(low.X, corner.X), std::min(low.Y, corner.Y) };
            high = { std::max(high.X, corner.X), std::max(high.Y, corner.Y) };
        }
        m_List.clip({ low.X, low.Y, high.X - low.X, high.Y - low.Y });
    }

    void Painter::popClip()
    {
        m_List.endClip();
    }

    float Painter::width() const noexcept
    {
        return m_Canvas.width();
    }

    void Painter::rectangle(const Rect& rect, Colour colour)
    {
        if (!visible(colour) || rect.Width <= 0.f || rect.Height <= 0.f)
        {
            return;
        }
        const Colour drawn = shown(colour);
        if (m_Transform.axisAligned())
        {
            const Point first = m_Transform.apply(rect.origin());
            const Point second = m_Transform.apply({ rect.X + rect.Width, rect.Y + rect.Height });
            const float left = std::min(first.X, second.X);
            const float top = std::min(first.Y, second.Y);
            m_List.rectangle(left, top, std::max(first.X, second.X) - left, std::max(first.Y, second.Y) - top, drawn);
            return;
        }
        const Point a = m_Transform.apply(rect.origin());
        const Point b = m_Transform.apply({ rect.X + rect.Width, rect.Y });
        const Point c = m_Transform.apply({ rect.X + rect.Width, rect.Y + rect.Height });
        const Point d = m_Transform.apply({ rect.X, rect.Y + rect.Height });
        m_List.triangle(a, b, c, drawn);
        m_List.triangle(a, c, d, drawn);
    }

    void Painter::outline(const Rect& rect, Colour colour, float thickness)
    {
        const float edge = std::min({ thickness, rect.Width * 0.5f, rect.Height * 0.5f });
        if (edge <= 0.f)
        {
            return;
        }
        rectangle({ rect.X, rect.Y, rect.Width, edge }, colour);
        rectangle({ rect.X, rect.Y + rect.Height - edge, rect.Width, edge }, colour);
        rectangle({ rect.X, rect.Y + edge, edge, rect.Height - 2.f * edge }, colour);
        rectangle({ rect.X + rect.Width - edge, rect.Y + edge, edge, rect.Height - 2.f * edge }, colour);
    }

    void Painter::line(Point from, Point to, Colour colour, float thickness)
    {
        if (!visible(colour))
        {
            return;
        }
        const Point a = m_Transform.apply(from);
        const Point b = m_Transform.apply(to);
        m_List.line(a, b, shown(colour), thickness * m_Transform.uniformScale());
    }

    void Painter::triangle(Point a, Point b, Point c, Colour colour)
    {
        if (!visible(colour))
        {
            return;
        }
        const Point first = m_Transform.apply(a);
        const Point second = m_Transform.apply(b);
        const Point third = m_Transform.apply(c);
        m_List.triangle(first, second, third, shown(colour));
    }

    void Painter::texturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour)
    {
        if (!visible(colour) || texture == 0)
        {
            return;
        }
        m_List.texturedTriangle(texture, { m_Transform.apply(corners[0]), m_Transform.apply(corners[1]), m_Transform.apply(corners[2]) }, uv, shown(colour));
    }

    void Painter::image(std::uint32_t image, const Rect& box, Colour colour)
    {
        if (!visible(colour) || box.Width <= 0.f || box.Height <= 0.f)
        {
            return;
        }
        const std::optional<interface::GameCanvas::AtlasImage> found = m_Canvas.atlasImage(image);
        if (!found)
        {
            return;
        }
        const float left = box.X + box.Width * found->ShiftX;
        const float top = box.Y + box.Height * found->ShiftY;
        const std::array<Point, 4> corners = { Point{ left, top }, Point{ left + box.Width, top }, Point{ left + box.Width, top + box.Height }, Point{ left, top + box.Height } };
        const interface::SpriteRect& cell = found->Cell;
        const std::array<Point, 4> uv = { Point{ cell.Left, cell.Top }, Point{ cell.Right, cell.Top }, Point{ cell.Right, cell.Bottom }, Point{ cell.Left, cell.Bottom } };
        texturedTriangle(found->Texture, { corners[0], corners[1], corners[2] }, { uv[0], uv[1], uv[2] }, colour);
        texturedTriangle(found->Texture, { corners[0], corners[2], corners[3] }, { uv[0], uv[2], uv[3] }, colour);
    }

    void Painter::glyph(std::int32_t button, std::string_view key, const Rect& box, Colour colour)
    {
        if (m_Glyphs)
        {
            image(m_Glyphs->glyph(button, key), box, colour);
        }
    }

    CapitalBand Painter::capitals(float size, TextFont font) const
    {
        return m_Canvas.capitals(size, font);
    }

    float Painter::measure(std::string_view text, float size, TextFont font) const
    {
        return m_Canvas.measure(text, size, font);
    }

    void Painter::text(std::string_view text, Point at, float size, Colour colour, TextAlign align, bool shadow, TextFont font)
    {
        if (!visible(colour) || text.empty())
        {
            return;
        }
        Point left = at;
        if (align != TextAlign::Left)
        {
            const float width = m_Canvas.measure(text, size, font);
            left.X -= align == TextAlign::Centre ? width * 0.5f : width;
        }
        const Point placed = m_Transform.apply(left);
        m_List.text(text, placed, size * m_Transform.uniformScale(), shown(colour), shadow, font);
    }
}
