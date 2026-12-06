#include <foundry/ui/scene/Painter.hpp>

#include "DrawList.hpp"

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/HUDLayout.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    Painter::Painter(DrawList& list, interface::GameCanvas& canvas) noexcept :
        m_List(list),
        m_Canvas(canvas)
    {
    }

    Colour Painter::shown(Colour colour) const noexcept
    {
        Colour drawn = faded(tinted(colour, m_Tint), m_Opacity);
        if (m_Ramp)
        {
            const auto through = [](const std::array<std::uint8_t, 256>& levels, float value)
            {
                return static_cast<float>(levels[static_cast<std::size_t>(std::clamp(value, 0.f, 1.f) * 255.f + 0.5f)]) / 255.f;
            };
            drawn = { through(m_Ramp->Red, drawn[0]), through(m_Ramp->Green, drawn[1]), through(m_Ramp->Blue, drawn[2]), drawn[3] };
        }
        return drawn;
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

    float Painter::measure(std::string_view text, float size, GameFont font) const
    {
        return m_Canvas.measure(text, size, font);
    }

    void Painter::text(std::string_view text, Point at, float size, Colour colour, TextAlign align, bool shadow, GameFont font)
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
