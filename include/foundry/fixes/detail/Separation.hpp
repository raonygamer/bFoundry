#pragma once

#include <foundry/black/CollisionAxes.hpp>

#include <cmath>

namespace foundry::fixes
{
    /// Chooses a single separating axis when the shapes supply no independent direction.
    ///
    /// @param first First shape projected by BLACK.
    /// @param second Second shape in the same frame.
    /// @return Finite unit direction perpendicular to a common segment if present.
    inline black::Vector4 CoincidentAxis(const black::CollisionAxes& first, const black::CollisionAxes& second) noexcept
    {
        black::Vector4 normal = {};
        for (unsigned i = 0; i < 3; ++i)
            normal[i] = first.Centre[i] - second.Centre[i];
        if (first.EdgeCount == 1 || second.EdgeCount == 1)
        {
            const auto& edge = first.EdgeCount == 1 ? first.Edges[0] : second.Edges[0];
            // Coincident capsules cannot separate along their length. Pick a
            // well-conditioned perpendicular even for a vertical segment.
            if (std::abs(edge[0]) > std::abs(edge[2]))
                normal = { -edge[1], edge[0], 0.f, 0.f };
            else
                normal = { 0.f, edge[2], -edge[1], 0.f };
        }
        const float length = std::hypot(normal[0], normal[1], normal[2]);
        if (!(length > 0.f) || !std::isfinite(length))
            return { 1.f, 0.f, 0.f, 0.f };
        for (unsigned i = 0; i < 3; ++i)
            normal[i] /= length;
        return normal;
    }
}
