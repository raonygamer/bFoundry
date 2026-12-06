#pragma once

#include <blackout/Export.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace blackout::ui::options
{
    // How one of the game's options pages is laid out in its Flash movie: where its rows
    // hang, the clip the runtime's rows copy, and the stock rows it shows.
    struct BLACKOUT_API OptionLayout
    {
        // The page's movie, as the front end names it.
        std::string_view Page;
        // The clip the rows hang from, in Main; empty where they hang from Main.
        std::string_view Holder;
        // The first stock button, in _level4; empty where the page's buttons are found
        // from the focus, by the labels they highlight.
        std::string_view FirstButton;
        // The first stock row's label clip, in the holder.
        std::string_view Anchor;
        // The path of the clip the runtime's rows are duplicated from.
        std::string_view SourceClip;
        // The rows' scale, their pitch and where their values end, in the holder's units; a
        // scale of 0 is the anchor's own.
        float Scale;
        float Pitch;
        float RightEdge;
        // The page's own rows: each row's clips, its label first.
        std::array<std::array<std::string_view, 3>, 5> Stock;
        // How many of Stock there are.
        std::size_t StockCount;
        // The text field of the page's title, which shows the page's; empty where the game's
        // own title stays.
        std::string_view TitleField = "$FE_OPTIONS";
        // The clip in Main the rows end above, the page's prompts; empty for as many rows
        // as VisibleRows.
        std::string_view Legend = {};
        std::size_t VisibleRows = 8;
        // A clip of the page's, at that depth in the holder, hidden with the stock rows; 0
        // for none.
        std::int32_t HiddenDepth = 0;
        // The layout whose game page a link's page shows over, Back returning here; null
        // for this one.
        const OptionLayout* Links = nullptr;
        // Whether the stock rows stay where they are, working as the game has them, the
        // runtime's rows following them at the pitch between the last two, scrolled within
        // the stock rows' span; otherwise they are hidden.
        bool KeepsStock = false;
        // The depth in Main of the panel whose backdrop a full-screen scene shows, its other
        // parts hidden; 0 for none.
        std::int32_t BackdropDepth = 0;

        // The options page of the title menu.
        static const OptionLayout Title;
        // The options page of the pause menu.
        static const OptionLayout Pause;
        // The title menu's PICTURE SETUP, whose page the runtime's PICTURE SETUP takes over.
        static const OptionLayout Picture;
        // The title menu's SOUND SETUP, whose rows the runtime's SOUND SETUP follows.
        static const OptionLayout Sound;

        // The layout of options page page, title or pause, case ignored as the front end's
        // page names are, or null.
        static const OptionLayout* find(std::string_view page) noexcept;
    };
}
