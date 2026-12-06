#pragma once

#include <foundry/ui/options/OptionCatalog.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::ui::options
{
    // What the options menus' commands, and the full-screen pages they open as MODS, are
    // pressed with and shown as: the player's keyboard keys and controller buttons, and their
    // glyphs, as the prompts' artwork's images (PromptAtlas), 1 plus the image's index, or 0.
    // On the title's thread.
    class OptionControls
    {
    public:
        // Whether command's key or button is held.
        virtual bool held(OptionCommand command) const = 0;
        virtual std::uint32_t glyph(OptionCommand command) const = 0;

        // Whether key, as input::DesktopKeys names it, or button, by the console's
        // controller's order, is held.
        virtual bool held(std::string_view key, std::int32_t button) const = 0;
        // button's glyph, or key's, as "K:T", while the keyboard is used.
        virtual std::uint32_t glyph(std::int32_t button, std::string_view key) const = 0;

    protected:
        ~OptionControls() = default;
    };
}
