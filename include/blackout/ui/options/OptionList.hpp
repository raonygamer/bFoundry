#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/animation/ClipViewport.hpp>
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
    // moves the focus through, and the page's title in the page's. Stock rows the page takes
    // lead its rows, and a layout's kept stock rows stay where they are, the page's rows
    // following them; both work as the game has them. Back goes to the game page it is
    // given, as the movie's own Back; a link's press reloads the same game page, for the
    // page it opens to show over it, and plays the game's error sound where that page is
    // empty. Rows that cannot change now are greyed out and take no presses. The rows
    // scroll with the focus within the page's window.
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
            // The focused row's page of its own settings, which the footer opens.
            OptionPage* Details = nullptr;
        };

        // Builds the rows over the page shown, once, then shows their values and changes
        // them with left, right and confirm, after the page's command. Back goes to
        // backPage, a game page.
        Result update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, const OptionLayout& layout, const animation::SelectorLayout& selector, std::string_view backPage, fixes::layout::MenuInput input);

        // Forgets the rows, for the next page, which shows with the row at focus focused.
        void reset(std::size_t focus = 0) noexcept;

        // Places the rows again where the movie has moved the page's first row, while the
        // page shows: each time the movie advances, as the page plays in and out.
        void follow();

        // The clip the rows hang from, while they are built.
        GPointer<apt::CIH> holder() const noexcept
        {
            return m_Holder;
        }

        // The clips that show the rows' values, which stay by the selector's right end as
        // the rows move.
        std::vector<bjit::Address> values() const;

        // The row focused, as the last update found it.
        std::size_t focused() const noexcept
        {
            return m_Focused;
        }

    private:
        struct Part
        {
            GPointer<apt::CIH> Clip;
            // Below the row's label.
            float Offset;
        };

        struct Row
        {
            GPointer<apt::CIH> Name;
            GPointer<apt::CIH> Value;
            // The button that takes the focus: the label's own for the page's rows.
            GPointer<apt::Value> Button;
            TextBindings::Binding Label;
            TextBindings::Binding Setting;
            OptionColumns Columns;
            // Where it is below the first row's place.
            float Y = 0.f;
            // A stock row's clips; none for the page's rows.
            std::vector<Part> Parts;
            // Whether a stock row was in the window: its clips are shown or hidden as it
            // comes in or goes out, and otherwise left as the movie has them, as it shows
            // only one of a setting's On and Off.
            bool Shown = false;
            // Whether a row of the page's can change now; shown greyed out where not.
            bool Available = true;
        };

        bool build(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, GPointer<apt::CIH> holder, std::string_view backPage);
        // Lays out the stock rows the page shows, before its own: false where the page is
        // not as the layout has it.
        bool addStock(GPointer<apt::CIH> holder, const OptionPage& page, float& next);
        float offsetFor(std::size_t index) const noexcept;
        void place();
        // Whether the rows are those of the page holder shows, as each load makes them anew.
        bool built(const OptionLayout& layout, GPointer<apt::CIH> holder) const;

        const OptionLayout* m_Layout = nullptr;
        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        std::vector<Row> m_Rows;
        // How many of the rows lead them as the game's own, and the first one's label.
        std::size_t m_Stock = 0;
        std::string_view m_FirstStock;
        TextBindings::Binding m_Title;
        // The first row's place, the rows' pitch and scale, the window's height below the
        // first row's place, and how far the rows are scrolled up.
        float m_Base = 0.f;
        float m_Pitch = 1.f;
        float m_Scale = 1.f;
        float m_Window = 0.f;
        float m_Offset = 0.f;
        std::size_t m_Restore = 0;
        std::size_t m_Focused = 0;
        animation::ClipViewport m_Viewport;
    };
}
