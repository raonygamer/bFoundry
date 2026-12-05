#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/options/OptionLayout.hpp>
#include <blackout/ui/options/OptionsViewport.hpp>

#include <cstddef>
#include <optional>
#include <string_view>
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

    // The runtime's entries on a game options page, one for each of its pages that is on that
    // menu, after the page's own rows and in their ring of buttons, scrolled with them. An entry's press
    // reloads the page, as its actionSelectPage, for the runtime's page to show over it.
    class BLACKOUT_API RootOptions
    {
    public:
        // Adds the entries to the page shown, once, and keeps the rows scrolled to the
        // focus; the index of the page whose entry was pressed, if one was.
        std::optional<std::size_t> update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, fixes::layout::MenuInput input);

    private:
        bool bind(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, GPointer<apt::CIH> holder, GPointer<apt::CIH> anchor);

        const OptionLayout* m_Layout = nullptr;
        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        std::vector<GPointer<apt::CIH>> m_Buttons;
        // The catalog's page of each entry.
        std::vector<std::size_t> m_Pages;
        OptionsViewport m_Viewport;
        // The entry to focus as the page shows again: the one last pressed.
        std::optional<std::size_t> m_Return;
        // The stock row to focus as the page shows again, from the page it opened.
        std::string_view m_StockReturn;
    };
}
