#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <array>

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::ui
{
    class MenuScript;
}

namespace blackout::ui::options
{
    // What the footer's commands are pressed with and shown as: the player's keyboard keys
    // and controller buttons, and their glyphs. On the title's thread.
    class FooterControls
    {
    public:
        // Whether command's key or button is held.
        virtual bool held(OptionCommand command) const = 0;
        // Shows command's key or button beside text, a prompt's text, on the next frame drawn.
        virtual void showGlyph(GPointer<apt::CIH> text, OptionCommand command) = 0;
        // Shows no glyph beside text.
        virtual void hideGlyph(GPointer<apt::CIH> text) = 0;

    protected:
        ~FooterControls() = default;
    };

    // A page's commands beside the menus' prompts, as Blackout Legacy offered them: APPLY
    // above DEFAULTS, right of BACK, each dimmed while it cannot run, and run as its key or
    // button goes down.
    class BLACKOUT_API OptionFooter
    {
    public:
        // Shows page's commands on the page shown, and runs the one pressed: whether one ran.
        bool update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, FooterControls& controls);

    private:
        struct Item
        {
            GPointer<apt::CIH> Clip;
            TextBindings::Binding Field;
            // A press that began while the command was hidden does not count.
            bool Held = true;
        };

        bool bind(MenuScript& script, TextBindings& texts, GPointer<apt::CIH> legend, FooterControls& controls);

        std::array<Item, 2> m_Items{};
        GPointer<apt::CIH> m_Legend;
    };
}
