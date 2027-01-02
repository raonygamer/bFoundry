#include <foundry/host/render/DrawTypes.hpp>

#include <cmath>

namespace foundry::host::render
{
    Frustum Frustum::FromClip(const std::array<float, 16>& clip) noexcept
    {
        Frustum result;
        for (std::size_t i = 0; i < result.Planes.size(); ++i)
        {
            auto& plane = result.Planes[i];
            // Clip against -w..w in X and Y and 0..w in Z. The near plane has no W term.
            for (std::size_t j = 0; j < plane.size(); ++j)
            {
                const float axis = clip[j * 4 + i / 2];
                plane[j] = i == 4 ? axis : clip[j * 4 + 3] + (i % 2 ? -axis : axis);
            }
            const float length = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
            if (!(length > 0.f) || !std::isfinite(length) || !std::isfinite(plane[3]))
                plane = {};
            else
                for (float& value : plane)
                    value /= length;
        }
        return result;
    }

    bool Frustum::Intersects(const DrawBounds& bounds) const noexcept
    {
        if (!(bounds.Radius >= 0.f))
            return true;
        const auto& p = bounds.Center;
        for (const auto& plane : Planes)
            if (p[0] * plane[0] + p[1] * plane[1] + p[2] * plane[2] + plane[3] < -bounds.Radius)
                return false;
        return true;
    }
}
