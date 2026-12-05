#pragma once

#include "fixes/FrontEndLayout.hpp"
#include "ui/FrontEndUpdate.hpp"
#include "ui/MenuScript.hpp"
#include "ui/TextBindings.hpp"
#include "ui/options/OptionList.hpp"
#include "ui/options/RootOptions.hpp"

#include <blackout/GSymbol.hpp>

#include <cstddef>
#include <optional>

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
    // menu's: an entry on the game's page for each of catalog's pages, which opens the page
    // over the game's. Runs in the front end's update, on the title's thread, once it has
    // read the frame's press and before the page's movie takes it. Placed as it is made,
    // before the title runs, where the game's code is as it expects and catalog has pages,
    // and removed as it is destroyed. catalog must outlive it.
    class OptionsMenu
    {
    public:
        // selector is the menus' selector as laid out, which the rows' values align to; it
        // must outlive the menu.
        // Its labels, titles and values show in the player's language, through texts.
        OptionsMenu(const GSymbolTable& symbols, FrontEndUpdate& frontEnd, i18n::Internationalization& texts, OptionCatalog& catalog, const animation::SelectorLayout& selector);

    private:
        void update(fixes::layout::FrontEnd& frontEnd);
        void open(std::size_t page, const OptionLayout& layout);
        void close();

        OptionCatalog& m_Catalog;
        const animation::SelectorLayout& m_Selector;
        const i18n::Captions& m_Captions;
        TextBindings m_Texts;
        MenuScript m_Script;
        RootOptions m_Root;
        OptionList m_List;
        // The page open, and the game page it shows over.
        std::optional<std::size_t> m_Page;
        const OptionLayout* m_Layout = nullptr;
        // Whether the open page has shown: until then, the game page reloads for it.
        bool m_Entered = false;
    };
}
