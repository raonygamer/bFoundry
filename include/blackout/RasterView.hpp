#pragma once
#include <cstdint>

namespace blackout
{
    struct RasterView
    {
        static constexpr std::uint32_t Ungrouped = UINT32_MAX;
        std::uint32_t Group = Ungrouped;
        float ScaleXY = 1.f, NearDepth{};
    };

    // Changes apply in draw submission order. Restore the returned state after a nested draw.
    struct RasterViews
    {
        RasterView (*Exchange)(RasterView view);

        RasterView exchange(RasterView view) const
        {
            return Exchange(view);
        }
    };

    inline constexpr char RasterViewsService[] = "render.raster.views.1";
}
