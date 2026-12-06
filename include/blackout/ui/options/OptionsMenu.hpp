#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>
#include <blackout/ui/animation/PreviewStage.hpp>
#include <blackout/ui/options/ControlSetup.hpp>
#include <blackout/ui/options/FullscreenScenes.hpp>
#include <blackout/ui/options/OptionFooter.hpp>
#include <blackout/ui/options/OptionList.hpp>
#include <blackout/ui/options/RootOptions.hpp>

#include <blackout/GSymbol.hpp>

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace blackout::i18n
{
    class Captions;
    class Internationalization;
}

namespace blackout::ui::animation
{
    class SelectorLayout;
}

namespace blackout::ui::options
{
    class OptionCatalog;
    struct OptionLayout;

    // The runtime's options in the game's own options menus, the title menu's and the pause
    // menu's: an entry on the game's page for each of catalog's pages on it, which opens the
    // page over the game's, rows on the title menu's CONTROLLER SETUP for the links of
    // catalog's control setup, which open theirs over the title's options page, and the
    // title menu's PICTURE SETUP and SOUND SETUP taken over by the catalog's. A page's
    // links open pages over the same game page, whose Back returns to the page they were
    // opened from, with its row focused. Runs in the front end's update, on the title's thread, once it has
    // read the frame's press and before the page's movie takes it. Placed as it is made,
    // before the title runs, where the game's code is as it expects and catalog has pages,
    // and removed as it is destroyed. catalog must outlive it.
    class BLACKOUT_API OptionsMenu
    {
    public:
        // selector is the menus' selector as laid out, which the rows' values align to; it
        // must outlive the menu.
        // Its labels, titles and values show in the player's language, through texts.
        OptionsMenu(const GSymbolTable& symbols, FrontEndUpdate& frontEnd, i18n::Internationalization& texts, OptionCatalog& catalog, const animation::SelectorLayout& selector);

        // How the pages' commands are pressed and shown, without which they are not offered;
        // before the title runs, outliving the menu.
        void setFooterControls(FooterControls* controls) noexcept
        {
            m_FooterControls = controls;
        }

        // The full-screen scene the pages' entries open, while it shows.
        FullscreenScenes& scenes() noexcept
        {
            return m_Scenes;
        }

        // Places the rows of the page shown where the movie has moved it, each time the movie
        // advances, before it draws: as the page plays in, and out after it has closed.
        void layOut(const animation::MenuFrame& frame);

        // The window over the paused world that DISPLAY, GRAPHICS and their pages open in the
        // pause menu, posed around the menus' draw.
        animation::PreviewStage& preview() noexcept
        {
            return m_Preview;
        }

    private:
        struct Parent
        {
            OptionPage* Page;
            std::size_t Focus;
        };

        void update(fixes::layout::FrontEnd& frontEnd);
        void updatePage(fixes::layout::FrontEnd& frontEnd, fixes::layout::MenuInput input);
        // Opens page over layout's game page, whose Back goes to backPage, a game page, and
        // focuses backButton there, a button in the movie's root, if any.
        void open(OptionPage& page, const OptionLayout& layout, std::string_view backPage, std::string_view backButton, std::size_t focus = 0);
        // Shows page in place of the one open, as the game page reloads.
        void show(OptionPage& page, std::size_t focus);
        void close();
        // Focuses the button Back returns to, once its page shows.
        void returnFocus();
        // Whether the page open previews its settings on the paused world.
        bool previews() const;

        OptionCatalog& m_Catalog;
        const animation::SelectorLayout& m_Selector;
        const i18n::Captions& m_Captions;
        TextBindings m_Texts;
        MenuScript m_Script;
        RootOptions m_Root;
        ControlSetup m_Setup;
        OptionList m_List;
        OptionFooter m_Footer;
        FullscreenScenes m_Scenes;
        animation::PreviewStage m_Preview;
        // Whether the menu shown is the pause menu, over the game's world.
        bool m_Paused = false;
        FooterControls* m_FooterControls = nullptr;
        // The page open, the game page it shows over, and the pages it was opened from.
        OptionPage* m_Page = nullptr;
        const OptionLayout* m_Layout = nullptr;
        std::vector<Parent> m_Parents;
        // Where Back goes from the first page opened, and the button it focuses there.
        std::string_view m_BackPage;
        std::string_view m_BackButton;
        bool m_ReturnFocus = false;
        // Whether the open page has shown: until then, the game page reloads for it.
        bool m_Entered = false;
        // The setup page that keeps its own rows while it shows, the runtime's not added to
        // it, as they could not be.
        const OptionLayout* m_Declined = nullptr;
        // The row of the page taken over to focus as it shows again, from the page its link
        // opened.
        std::size_t m_TakeoverFocus = 0;
    };
}
