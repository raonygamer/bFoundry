#include <foundry/debug/WorldProbe.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Game.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::debug
{
    namespace
    {
        /// The trace's arguments, in title memory aligned for its loads.
        struct Line
        {
            black::WorldHit Hit;  ///< The result.
            black::Vector4 Start; ///< The line's start.
            black::Vector4 End;   ///< The line's end.
        };

        /// @param point A position.
        /// @return Whether the trace can take it.
        bool IsSound(const black::Vector3& point)
        {
            return std::ranges::all_of(point, [](float value)
            {
                return std::isfinite(value) && std::abs(value) < 100000.f;
            });
        }
    }

    std::optional<WorldContact> WorldProbe::Trace(const black::Vector3& from, const black::Vector3& to, std::uint32_t surfaces)
    {
        const GPointer<black::World> world = black::World::Current ? *black::World::Current : nullptr;
        if (!world || !black::WorldHit::Trace || !IsSound(from) || !IsSound(to))
        {
            return std::nullopt;
        }
        constexpr std::uint32_t Mask = alignof(black::WorldHit) - 1;
        const GPointer<std::byte> block = GAllocator::Allocate<std::byte>(sizeof(Line) + Mask);
        if (!block)
        {
            return std::nullopt;
        }
        const GPointer<Line> line = (block + ((0u - block.GetAddress()) & Mask)).As<Line>();
        *line = {};
        line->Start = { from[0], from[1], from[2], 0.f };
        line->End = { to[0], to[1], to[2], 0.f };
        const bool met = black::WorldHit::Trace(GPointer<const black::Vector4>::Of(&line->Start), GPointer<const black::Vector4>::Of(&line->End), world, surfaces, 0, 0, GPointer<black::WorldHit>::Of(&line->Hit));
        const black::WorldHit hit = line->Hit;
        GAllocator::Free(block);
        if (!met)
        {
            return std::nullopt;
        }
        const float length = std::hypot(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
        return WorldContact{ { hit.Point[0], hit.Point[1], hit.Point[2] }, { hit.Normal[0], hit.Normal[1], hit.Normal[2] }, hit.Entity, hit.Fraction * length };
    }
}
