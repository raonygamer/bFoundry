#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::debug
{
    /// Shared geometry for the title and host-only workspaces. Dock tiles are relative to the
    /// available area so the same arrangement survives changes of output size.
    struct FOUNDRY_API WindowPlacement
    {
        scene::Rect Floating; ///< Last free placement.
        scene::Rect Tile;     ///< Relative dock placement or empty.
        scene::Rect Bounds;   ///< Current logical bounds.

        /// @param area Usable desktop.
        /// @param minimum Smallest usable tool dimensions.
        void Fit(scene::Rect area, scene::Point minimum);
        /// @param cursor Pointer at press.
        /// @param resize True for a lower-right resize.
        /// @return Pointer offset to keep fixed while moving.
        scene::Point Grab(scene::Point cursor, bool resize);
        /// @param cursor Current pointer.
        /// @param offset Pointer offset at press.
        /// @param resize True when dragging the sizing grip.
        void Move(scene::Point cursor, scene::Point offset, bool resize);
        /// @param cursor Pointer in workspace coordinates.
        /// @param area Desktop except toolbars.
        /// @return A fractional tile near the edges, empty elsewhere.
        static scene::Rect Target(scene::Point cursor, scene::Rect area);
        /// @param tile Fractional placement.
        /// @param area Desktop except toolbars.
        /// @return Inset bounds of the selected tile.
        static scene::Rect Dock(scene::Rect tile, scene::Rect area);
    };
}
