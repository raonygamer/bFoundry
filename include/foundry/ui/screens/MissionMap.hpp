#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::screens
{
    /// The scrolling strip of satellite photographs between Mission Select's rails.
    ///
    /// @note MapBG consists of five pairs of tiles. The first pair is drawn at native size and the
    ///       remaining pairs are enlarged by half. All texture handles belong to FEMain.
    class FOUNDRY_API MissionMap
    {
    public:
        static constexpr unsigned Count = 8; ///< Locations in the campaign artwork.

        /// Resolves the original tiles while the front end holds them.
        ///
        /// @return No component if any required photograph is unavailable.
        static std::optional<MissionMap> Load();

        /// Targets one location, interpolating from the current view even during rapid navigation.
        ///
        /// @param level Zero-based campaign mission.
        /// @param animate Play the transition from the previous location.
        void Select(unsigned level, bool animate) noexcept;

        /// Advances the map pan, target scan and rolling highlight.
        ///
        /// @param frames Fractional 30 Hz frames at the menu's current speed.
        /// @param animate Whether to animate or hold the finished pose.
        void Advance(float frames, bool animate) noexcept;

        /// Draws the visible tiles and the locator inside the window's clip.
        ///
        /// @param painter Scene drawing commands.
        /// @param size Aperture size at rest in stage units.
        void Draw(scene::Painter& painter, scene::Point size) const;

    private:
        /// Traces the target, then scans across its grid.
        ///
        /// @param painter Scene drawing commands.
        /// @param centre Target centre in the visible crop.
        void DrawTarget(scene::Painter& painter, scene::Point centre) const;

        /// Replays Common's number counters and small text strips alongside the target.
        ///
        /// @param painter Scene drawing commands.
        /// @param corner Top left of the target grid.
        /// @param age Frames since the grid appeared.
        void DrawCodes(scene::Painter& painter, scene::Point corner, float age) const;

        std::array<std::uint32_t, 10> tiles = {}; ///< Photograph pairs in map order.
        std::uint32_t scan = 0;                   ///< Scan stripe on the extra map page.
        std::uint32_t codes = 0;                  ///< Common's static text strips.
        unsigned mission = 0;                     ///< Destination selected on the campaign map.
        scene::Point marker;                      ///< Centre of the moving acquisition square in the aperture.
        scene::Point markerFrom;                  ///< Starting position, retained across interrupted moves.
        scene::Point from;                        ///< Starting crop origin of the current transition.
        scene::Point origin;                      ///< Current crop origin in MapBG units.
        float brightness = 1.f;                   ///< Map photograph modulation, independent of the locator.
        float initialBrightness = 1.f;            ///< Exposure at the start of this move.
        float blackout = 0.f;                     ///< First black frame, zero for a continuous pan.
        float duration = 0.f;                     ///< Time until the next location is acquired.
        float pan = 0.f;                          ///< Time elapsed while moving between photographs.
        float highlight = 0.f;                    ///< Phase of the grid highlight after the outline closes.
        float trace = 0.f;                        ///< Elapsed target animation frames.
        float sweep = 0.f;                        ///< Phase of the looping sweep across the photograph.
    };
}
