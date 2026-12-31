#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Path.hpp>

#include <memory>

/// The player's HUD drawn by the runtime: its panels, what they show and the events that let mods change them.
namespace foundry::ui::hud
{
    /// The figures of the health and weapon panels, in pixels of the title's 480 lines.
    ///
    /// They follow the title's own sprites, the image HUD4bit in GlobData.bin, where one texel is one such pixel. Shared
    /// by every panel, so a mod's can use them too.
    struct FOUNDRY_API PanelArtwork
    {
        /// Extent of a stroke of the gauges.
        static constexpr scene::Point StrokeSize = { 12.f, 12.f };
        /// Extent of the upper plate.
        static constexpr scene::Point TopSize = { 134.f, 29.f };
        /// Extent of the lower plate.
        static constexpr scene::Point BottomSize = { 93.f, 25.f };
        /// Extent of a medkit.
        static constexpr scene::Point MedkitSize = { 12.f, 12.f };
        /// Extent of the hand grenade.
        static constexpr scene::Point GrenadeSize = { 9.f, 14.f };
        /// Extent of the glow behind a count that grew.
        static constexpr scene::Point GlowSize = { 16.f, 16.f };

        std::shared_ptr<const scene::Path> TopPlate;    ///< Upper plate, as the health panel has it.
        std::shared_ptr<const scene::Path> TopEdge;     ///< Light along its upper edge.
        std::shared_ptr<const scene::Path> BottomPlate; ///< Lower plate, as the health panel has it.
        std::shared_ptr<const scene::Path> BottomEdge;  ///< Light along its upper edge.
        std::shared_ptr<const scene::Path> Rising;      ///< Stroke leaning like a slash.
        std::shared_ptr<const scene::Path> Falling;     ///< Stroke leaning like a backslash.
        std::shared_ptr<const scene::Path> Medkit;      ///< Cross of a medkit.
        std::shared_ptr<const scene::Path> Grenade;     ///< Hand grenade with its ring.
        std::shared_ptr<const scene::Path> Glow;        ///< Round spot fading to its rim.

        /// @return The figures, made on first use.
        static const PanelArtwork& Get();

    private:
        /// Traces every figure.
        PanelArtwork();
    };
}
