#pragma once

#include "apt/AptCharacter.hpp"
#include "fixes/FrontEndLayout.hpp"
#include "ui/TextBindings.hpp"
#include "ui/options/OptionColumns.hpp"
#include "ui/options/OptionLayout.hpp"

#include <cstddef>
#include <vector>

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::ui
{
    class MenuScript;
}

namespace blackout::ui::animation
{
    class SelectorLayout;
}

namespace blackout::ui::options
{
    struct OptionPage;

    // An options page of the runtime's, shown over a game options page: the stock rows
    // hidden, a row for each option copied from the first stock row as buttons the movie
    // moves the focus through, and the page's title in the page's. Back goes to the same
    // game page, as the movie's own Back. Eight rows show at once, scrolled with the focus.
    class OptionList
    {
    public:
        // Builds the rows over the page shown, once, then shows their values and changes
        // them with left, right and confirm. False where the page is not as layout has it.
        bool update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, const OptionLayout& layout, const animation::SelectorLayout& selector, fixes::layout::MenuInput input);

        // Forgets the rows, for the next page.
        void reset() noexcept;

    private:
        struct Row
        {
            GPointer<apt::CIH> Name;
            GPointer<apt::CIH> Value;
            TextBindings::Binding Label;
            TextBindings::Binding Setting;
            OptionColumns Columns;
        };

        bool build(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, GPointer<apt::CIH> holder);
        std::size_t topFor(std::size_t index) const noexcept;
        void place();

        const OptionLayout* m_Layout = nullptr;
        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        std::vector<Row> m_Rows;
        TextBindings::Binding m_Title;
        std::size_t m_Top = 0;
    };
}
