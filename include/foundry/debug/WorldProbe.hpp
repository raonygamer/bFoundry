#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Collision.hpp>

#include <cstdint>
#include <optional>

namespace foundry::debug
{
    /// What a line through the world met first.
    struct WorldContact
    {
        black::Vector3 Point;  ///< Where, in world metres.
        black::Vector3 Normal; ///< The surface's direction there.
        GPointer<void> Entity; ///< The prop or character met, or null for the level's own geometry.
        float Distance;        ///< Metres from the line's start.
    };

    /// Finds what is in the way between two points of the running level, as the game's characters find their ground.
    class FOUNDRY_API WorldProbe
    {
    public:
        static constexpr std::uint32_t Geometry = black::WorldHit::Geometry; ///< The level's own geometry alone.
        static constexpr std::uint32_t Ground = black::WorldHit::Ground;     ///< The level's geometry and its props.

        /// @param from The line's start.
        /// @param to The line's end.
        /// @param surfaces What it meets, Geometry or Ground.
        /// @return The nearest contact, or none for a clear line, outside a level or on a release without the trace.
        /// @note Called on the title's thread.
        static std::optional<WorldContact> Trace(const black::Vector3& from, const black::Vector3& to, std::uint32_t surfaces = Ground);
    };
}
