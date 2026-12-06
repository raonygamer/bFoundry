#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/options/OptionLayout.hpp>
#include <blackout/ui/options/OptionsViewport.hpp>

#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::ui
{
    class MenuScript;
    class TextBindings;
}

namespace blackout::ui::options
{
    class OptionCatalog;
    struct OptionPage;

    // The runtime's entries on a game options page, one for each of its pages that is on that
    // menu, after the page's own rows and in their ring of buttons, scrolled with them. An entry's press
    // reloads the page, as its actionSelectPage, for the runtime's page to show over it.
    class BLACKOUT_API RootOptions
    {
    public:
        // Adds the entries to the page shown, once, and keeps the rows scrolled to the
        // focus; the page whose entry was pressed, if one was.
        OptionPage* update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, fixes::layout::MenuInput input);
        // Scrolls the rows to the focus again and the entries to where the movie has moved the
        // first row, while the page with the entries shows: each time the movie advances, as
        // the page plays in and out.
        void follow();

    private:
        // The page's holder and first row, as layout has them in the page shown.
        static std::pair<GPointer<apt::CIH>, GPointer<apt::CIH>> find(const OptionLayout& layout);
        // Whether the entries are on the page shown, as each load makes its clips anew.
        bool bound(const OptionLayout& layout, GPointer<apt::CIH> holder, GPointer<apt::CIH> anchor) const;
        bool bind(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, GPointer<apt::CIH> holder, GPointer<apt::CIH> anchor);

        const OptionLayout* m_Layout = nullptr;
        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        std::vector<GPointer<apt::CIH>> m_Buttons;
        // The catalog's page of each entry.
        std::vector<OptionPage*> m_Pages;
        OptionsViewport m_Viewport;
        // The entry to focus as the page shows again: the one last pressed.
        std::optional<std::size_t> m_Return;
        // The stock row to focus as the page shows again, from the page it opened.
        std::string_view m_StockReturn;
    };
}
