#include <foundry/ui/debug/WindowPlacement.hpp>

#include <algorithm>

namespace foundry::ui::debug
{
    using namespace scene;

    void WindowPlacement::Fit(Rect area, Point minimum)
    {
        Floating.Width = std::clamp(Floating.Width, std::min(minimum.X, area.Width), area.Width);
        Floating.Height = std::clamp(Floating.Height, std::min(minimum.Y, area.Height), area.Height);
        Floating.X = std::clamp(Floating.X, area.X, area.X + area.Width - Floating.Width);
        Floating.Y = std::clamp(Floating.Y, area.Y, area.Y + area.Height - Floating.Height);
        Bounds = Tile.Width > 0.f ? Dock(Tile, area) : Floating;
    }

    Point WindowPlacement::Grab(Point cursor, bool resize)
    {
        const Point local = cursor - Bounds.GetOrigin();
        Tile = {};
        if (resize)
        {
            Floating = Bounds;
            return local - Bounds.GetSize();
        }
        return { local.X * Floating.Width / Bounds.Width, local.Y };
    }

    void WindowPlacement::Move(Point cursor, Point offset, bool resize)
    {
        const Point corner = cursor - offset;
        if (resize)
        {
            Floating.Width = corner.X - Floating.X;
            Floating.Height = corner.Y - Floating.Y;
        }
        else
        {
            Floating.X = corner.X;
            Floating.Y = corner.Y;
        }
    }

    Rect WindowPlacement::Target(Point cursor, Rect area)
    {
        constexpr float Snap = 24.f;
        const Point point = cursor - area.GetOrigin();
        const bool left = point.X <= Snap;
        const bool right = point.X >= area.Width - Snap;
        const bool top = point.Y <= Snap;
        const bool bottom = point.Y >= area.Height - Snap;
        if (!left && !right && !top && !bottom)
        {
            return {};
        }
        return { right ? .5f : 0.f, bottom ? .5f : 0.f, left || right ? .5f : 1.f, top || bottom ? .5f : 1.f };
    }

    Rect WindowPlacement::Dock(Rect tile, Rect area)
    {
        constexpr float Rim = 4.f;
        return { area.X + tile.X * area.Width + Rim, area.Y + tile.Y * area.Height + Rim, tile.Width * area.Width - 2.f * Rim, tile.Height * area.Height - 2.f * Rim };
    }
}
