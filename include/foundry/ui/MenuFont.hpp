#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Font.hpp>

#include <foundry/GPointer.hpp>

#include <string_view>

// The game's bitmap fonts, as the menus measure text in them.
namespace foundry::ui
{
    using black::Font;

    // The menus' font: the game's second, or its first where there is no second; null while
    // the game has none.
    FOUNDRY_API GPointer<const Font> GetMenuFont() noexcept;

    // The game's first font, which the movies' "ITC Machine Std" is drawn in
    // (black::Game::FontNamed); null while the game has none.
    FOUNDRY_API GPointer<const Font> GetBigFont() noexcept;

    // The width text, UTF-8, takes in font, in the font's units, as the game lays a line out.
    FOUNDRY_API float Measure(GPointer<const Font> font, std::string_view text) noexcept;
}
