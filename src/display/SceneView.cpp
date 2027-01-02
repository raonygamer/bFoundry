#include <foundry/display/SceneView.hpp>

#include <foundry/black/Display.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    graphics::LinearFog SceneFog(float distance, const std::array<float, 3>& color, float density) noexcept
    {
        if (!(distance > 0.f && density > 0.f) || !std::isfinite(distance) || !std::isfinite(density))
            return {};
        // USA 0x16FAC0 starts the ramp at one percent of the view distance.
        const float start = distance * 0.01f;
        const float rate = density / (distance - start);
        if (!std::isfinite(rate))
            return {};
        graphics::LinearFog fog = { color, std::min(density, 1.f), start, rate };
        for (auto& channel : fog.Color)
        {
            if (!std::isfinite(channel))
                return {};
            channel = std::clamp(channel, 0.f, 1.f);
        }
        return fog;
    }

    graphics::View SceneView(const black::Display& display, std::uint64_t id, host::render::Extent size, bool cut) noexcept
    {
        // The row-major source already stores the columns of its transpose. Depth and W are unchanged.
        graphics::View view = { id, size, display.View.WorldToClip, cut };
        for (std::size_t y = 1; y < view.Clip.size(); y += 4)
            view.Clip[y] = -view.Clip[y];
        return view;
    }
}
