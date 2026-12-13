#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Font.hpp>

#include <foundry/GPointer.hpp>

#include <string_view>

/// The front end's movies, native menu pages and scenes drawn over the game.
namespace foundry::ui
{
    /// Bitmap font used for the menus' text measurements.
    using black::Font;

    /// Selects the game's font for menu text.
    ///
    /// @return The second font, falling back to the first, or null while neither is loaded.
    FOUNDRY_API GPointer<const Font> GetMenuFont() noexcept;

    /// Selects the bitmap font used for large menu headings.
    ///
    /// @return The first font, or null while unavailable.
    /// @note BLACK maps the movies' ITC Machine Std to this slot in black::Game::FontNamed.
    FOUNDRY_API GPointer<const Font> GetBigFont() noexcept;

    /// Measures a single line from the first glyph's left edge through the last glyph's ink.
    ///
    /// @param font Game bitmap font supplying advances, spacing and horizontal scale.
    /// @param text UTF-8 line to measure.
    /// @return Width in font units, or zero for empty text or an absent or empty font.
    FOUNDRY_API float Measure(GPointer<const Font> font, std::string_view text) noexcept;
}
