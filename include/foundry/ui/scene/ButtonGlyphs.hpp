#pragma once

#include <cstdint>
#include <string_view>

namespace foundry::ui::scene
{
    // The glyphs of the buttons the player presses, as the device in use shows them: the
    // controller's own button, or a key's while the keyboard is used. The scene stack draws
    // ButtonGlyph through it, and records its scenes again as state changes. On the title's
    // thread.
    class ButtonGlyphs
    {
    public:
        // button's glyph, by the console's controller's order, or key's, as "K:ENTER", while
        // the keyboard is used: the prompts' artwork's image (PromptAtlas), 1 plus its index,
        // or 0 where there is none.
        virtual std::uint32_t Glyph(std::int32_t button, std::string_view key) const = 0;
        // Changes as the glyphs it gives do.
        virtual std::uint64_t GetState() const = 0;

    protected:
        ButtonGlyphs() = default;
        ButtonGlyphs(const ButtonGlyphs&) = default;
        ButtonGlyphs& operator=(const ButtonGlyphs&) = default;
        ~ButtonGlyphs() = default;
    };
}
