#include <foundry/display/SceneView.hpp>

#include <foundry/black/Display.hpp>

namespace foundry::display
{
    graphics::View SceneView(const black::Display& display, std::uint64_t id, host::render::Extent size, bool cut) noexcept
    {
        // The row-major source already stores the columns of its transpose. Depth and W are unchanged.
        graphics::View view = { id, size, display.WorldToClip, cut };
        for (std::size_t y = 1; y < view.Clip.size(); y += 4)
            view.Clip[y] = -view.Clip[y];
        return view;
    }
}
