#include <foundry/ui/scene/Painter.hpp>

#include <foundry/ui/scene/DrawList.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/scene/ButtonGlyphs.hpp>

#include <algorithm>
#include <array>

namespace foundry::ui::scene
{
    Painter::Painter(DrawList& drawList, interface::GameCanvas& gameCanvas, const ButtonGlyphs* glyphDrawer) noexcept :
        list(drawList),
        canvas(&gameCanvas),
        glyphs(glyphDrawer)
    {
    }

    Painter::Painter(DrawList& drawList, Point size, text::NativeFont& nativeFont) noexcept :
        list(drawList),
        extent(size),
        directFont(&nativeFont),
        glyphs(nullptr)
    {
    }

    Colour Painter::Shown(Colour colour) const noexcept
    {
        return Faded(colourTransform.Apply(Tinted(colour, tint)), opacity);
    }

    void Painter::PushClip(const Rect& box)
    {
        const std::array<Point, 4> corners = { transform.Apply(box.GetOrigin()), transform.Apply({ box.X + box.Width, box.Y }), transform.Apply({ box.X, box.Y + box.Height }), transform.Apply({ box.X + box.Width, box.Y + box.Height }) };
        Point low = corners[0];
        Point high = corners[0];
        for (const Point& corner : corners)
        {
            low = { std::min(low.X, corner.X), std::min(low.Y, corner.Y) };
            high = { std::max(high.X, corner.X), std::max(high.Y, corner.Y) };
        }
        list.Clip({ low.X, low.Y, high.X - low.X, high.Y - low.Y });
    }

    void Painter::PopClip()
    {
        list.EndClip();
    }

    float Painter::GetWidth() const noexcept
    {
        return canvas ? canvas->GetWidth() : extent.X;
    }

    void Painter::Rectangle(const Rect& rect, Colour colour)
    {
        if (!IsVisible(colour) || rect.Width <= 0.f || rect.Height <= 0.f)
        {
            return;
        }
        const Colour drawn = Shown(colour);
        if (transform.IsAxisAligned())
        {
            const Point first = transform.Apply(rect.GetOrigin());
            const Point second = transform.Apply({ rect.X + rect.Width, rect.Y + rect.Height });
            const float left = std::min(first.X, second.X);
            const float top = std::min(first.Y, second.Y);
            list.Rectangle(left, top, std::max(first.X, second.X) - left, std::max(first.Y, second.Y) - top, drawn);
            return;
        }
        const Point a = transform.Apply(rect.GetOrigin());
        const Point b = transform.Apply({ rect.X + rect.Width, rect.Y });
        const Point c = transform.Apply({ rect.X + rect.Width, rect.Y + rect.Height });
        const Point d = transform.Apply({ rect.X, rect.Y + rect.Height });
        list.Triangle(a, b, c, drawn);
        list.Triangle(a, c, d, drawn);
    }

    void Painter::Outline(const Rect& rect, Colour colour, float thickness)
    {
        const float edge = std::min({ thickness, rect.Width * 0.5f, rect.Height * 0.5f });
        if (edge <= 0.f)
        {
            return;
        }
        Rectangle({ rect.X, rect.Y, rect.Width, edge }, colour);
        Rectangle({ rect.X, rect.Y + rect.Height - edge, rect.Width, edge }, colour);
        Rectangle({ rect.X, rect.Y + edge, edge, rect.Height - 2.f * edge }, colour);
        Rectangle({ rect.X + rect.Width - edge, rect.Y + edge, edge, rect.Height - 2.f * edge }, colour);
    }

    void Painter::Line(Point from, Point to, Colour colour, float thickness)
    {
        if (!IsVisible(colour))
        {
            return;
        }
        const Point a = transform.Apply(from);
        const Point b = transform.Apply(to);
        list.Line(a, b, Shown(colour), thickness * transform.GetUniformScale());
    }

    void Painter::Triangle(Point a, Point b, Point c, Colour colour)
    {
        if (!IsVisible(colour))
        {
            return;
        }
        const Point first = transform.Apply(a);
        const Point second = transform.Apply(b);
        const Point third = transform.Apply(c);
        list.Triangle(first, second, third, Shown(colour));
    }

    void Painter::TexturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour)
    {
        if (!canvas || !IsVisible(colour) || texture == 0)
        {
            return;
        }
        list.TexturedTriangle(texture, { transform.Apply(corners[0]), transform.Apply(corners[1]), transform.Apply(corners[2]) }, uv, Shown(colour));
    }

    void Painter::Fill(std::shared_ptr<const Path> path, Point at, Point scale, Colour colour)
    {
        if (!path || path->IsEmpty() || !IsVisible(colour))
        {
            return;
        }
        list.Fill(std::move(path), transform * Affine::Translation(at) * Affine::Scaling(scale), Shown(colour));
    }

    void Painter::NativeImage(std::uint32_t image, const Rect& box, Colour colour)
    {
        if (!canvas || !image || !IsVisible(colour) || box.Width <= 0.f || box.Height <= 0.f)
        {
            return;
        }
        const Point origin = transform.Apply({ box.X, box.Y });
        const Point right = transform.Apply({ box.X + box.Width, box.Y });
        const Point bottom = transform.Apply({ box.X, box.Y + box.Height });
        list.NativeImage(image, { origin, right, bottom }, Shown(colour));
    }

    void Painter::Image(std::uint32_t image, const Rect& box, Colour colour)
    {
        if (!IsVisible(colour) || box.Width <= 0.f || box.Height <= 0.f)
        {
            return;
        }
        if (!canvas)
        {
            return;
        }
        const std::optional<interface::GameCanvas::AtlasImage> found = canvas->GetAtlasImage(image);
        if (!found)
        {
            return;
        }
        const float left = box.X + box.Width * found->ShiftX;
        const float top = box.Y + box.Height * found->ShiftY;
        const std::array<Point, 4> corners = { Point{ left, top }, Point{ left + box.Width, top }, Point{ left + box.Width, top + box.Height }, Point{ left, top + box.Height } };
        const interface::SpriteRect& cell = found->Cell;
        const std::array<Point, 4> uv = { Point{ cell.Left, cell.Top }, Point{ cell.Right, cell.Top }, Point{ cell.Right, cell.Bottom }, Point{ cell.Left, cell.Bottom } };
        TexturedTriangle(found->Texture, { corners[0], corners[1], corners[2] }, { uv[0], uv[1], uv[2] }, colour);
        TexturedTriangle(found->Texture, { corners[0], corners[2], corners[3] }, { uv[0], uv[2], uv[3] }, colour);
    }

    void Painter::Glyph(std::int32_t button, std::string_view key, const Rect& box, Colour colour)
    {
        if (glyphs)
        {
            Image(glyphs->Glyph(button, key), box, colour);
        }
    }

    CapitalBand Painter::Capitals(float size, TextFont font) const
    {
        if (directFont)
        {
            const auto capitals = directFont->GetCapitals(size);
            return { capitals.Top, capitals.Height };
        }
        return canvas->Capitals(size, font);
    }

    float Painter::Measure(std::string_view text, float size, TextFont font) const
    {
        return directFont ? directFont->Measure(text, size) : canvas->Measure(text, size, font);
    }

    void Painter::Text(std::string_view text, Point at, float size, Colour colour, TextAlign align, bool shadow, TextFont font)
    {
        if (!IsVisible(colour) || text.empty())
        {
            return;
        }
        Point left = at;
        if (align != TextAlign::Left)
        {
            const float width = Measure(text, size, font);
            left.X -= align == TextAlign::Centre ? width * 0.5f : width;
        }
        const Point placed = transform.Apply(left);
        list.Text(text, placed, size * transform.GetUniformScale(), Shown(colour), shadow, directFont ? TextFont(*directFont) : font);
    }
}
