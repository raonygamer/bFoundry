#pragma once

namespace blackout
{
    struct RasterDimensions
    {
        float Aspect, RenderHeight;
    };

    struct RasterLayers
    {
        RasterDimensions (*Dimensions)();
        void (*SetForeground)(bool);
        void (*SetOverlay)(bool);

        RasterDimensions dimensions() const
        {
            return Dimensions();
        }

        void setForeground(bool enabled) const
        {
            SetForeground(enabled);
        }

        void setOverlay(bool enabled) const
        {
            SetOverlay(enabled);
        }
    };

    inline constexpr char RasterLayersService[] = "render.raster.layers.1";
}
