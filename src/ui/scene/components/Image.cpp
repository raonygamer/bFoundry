#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Image.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <array>

namespace foundry::ui::scene
{
    static_assert(SizingComponent<Image>, "Image must draw and size its node: NodeTree finds it by these member functions' names");

    Point Image::ContentSize(const NodeTree&) const
    {
        return Natural;
    }

    void Image::Draw(Painter& painter, Point size) const
    {
        if (ID == 0 || size.X <= 0.f || size.Y <= 0.f)
        {
            return;
        }
        Rect box = { 0.f, 0.f, size.X, size.Y };
        Rect uv = UV;
        const bool shaped = Fit != Scaling::Stretch && Natural.X > 0.f && Natural.Y > 0.f;
        if (shaped && (Fit == Scaling::Contain || Kind == Source::Prompt))
        {
            const float scale = std::min(size.X / Natural.X, size.Y / Natural.Y);
            const Point shown = Natural * scale;
            box = { Align.X * (size.X - shown.X), Align.Y * (size.Y - shown.Y), shown.X, shown.Y };
        }
        else if (shaped)
        {
            // The part of it the slot shows, around Align.
            const float scale = std::max(size.X / Natural.X, size.Y / Natural.Y);
            const Point kept = { size.X / (Natural.X * scale), size.Y / (Natural.Y * scale) };
            uv = { UV.X + Align.X * (1.f - kept.X) * UV.Width, UV.Y + Align.Y * (1.f - kept.Y) * UV.Height, kept.X * UV.Width, kept.Y * UV.Height };
        }
        if (Kind == Source::Prompt)
        {
            painter.Image(ID, box, Tint);
            return;
        }
        const std::array<Point, 4> corners = { Point{ box.X, box.Y }, Point{ box.X + box.Width, box.Y }, Point{ box.X + box.Width, box.Y + box.Height }, Point{ box.X, box.Y + box.Height } };
        const std::array<Point, 4> mapped = { Point{ uv.X, uv.Y }, Point{ uv.X + uv.Width, uv.Y }, Point{ uv.X + uv.Width, uv.Y + uv.Height }, Point{ uv.X, uv.Y + uv.Height } };
        painter.TexturedTriangle(ID, { corners[0], corners[1], corners[2] }, { mapped[0], mapped[1], mapped[2] }, Tint);
        painter.TexturedTriangle(ID, { corners[0], corners[2], corners[3] }, { mapped[0], mapped[2], mapped[3] }, Tint);
    }
}
