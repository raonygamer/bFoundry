#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/options/OptionColumns.hpp>
#include <blackout/ui/options/OptionLayout.hpp>

#include <cstddef>
#include <string_view>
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
    // moves the focus through, and the page's title in the page's. Back goes to the game
    // page it is given, as the movie's own Back; a link's press reloads the same game page,
    // for the page it opens to show over it. Eight rows show at once, scrolled with the
    // focus.
    class BLACKOUT_API OptionList
    {
    public:
        struct Result
        {
            // Whether the page is shown: false where it is not as layout has it.
            bool Shown = true;
            // Whether the page took the frame's press itself, which the menus then must not.
            bool Taken = false;
            // The page a link's press opens.
            OptionPage* Opened = nullptr;
        };

        // Builds the rows over the page shown, once, then shows their values and changes
        // them with left, right and confirm, after the page's command. Back goes to
        // backPage, a game page.
        Result update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, const OptionLayout& layout, const animation::SelectorLayout& selector, std::string_view backPage, fixes::layout::MenuInput input);

        // Forgets the rows, for the next page, which shows with the row at focus focused.
        void reset(std::size_t focus = 0) noexcept;

        // The row focused, as the last update found it.
        std::size_t focused() const noexcept
        {
            return m_Focused;
        }

    private:
        struct Row
        {
            GPointer<apt::CIH> Name;
            GPointer<apt::CIH> Value;
            TextBindings::Binding Label;
            TextBindings::Binding Setting;
            OptionColumns Columns;
        };

        bool build(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, GPointer<apt::CIH> holder, std::string_view backPage);
        std::size_t topFor(std::size_t index) const noexcept;
        void place();

        const OptionLayout* m_Layout = nullptr;
        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        std::vector<Row> m_Rows;
        TextBindings::Binding m_Title;
        std::size_t m_Top = 0;
        // The rows that fit on the page, and their scale.
        std::size_t m_Visible = 1;
        float m_Scale = 1.f;
        std::size_t m_Restore = 0;
        std::size_t m_Focused = 0;
    };
}
