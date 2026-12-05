#pragma once

#include <blackout/Export.hpp>

#include <array>
#include <cstddef>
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
        // The first stock button, in _level4.
        std::string_view FirstButton;
        // The first stock row's label clip, in the holder.
        std::string_view Anchor;
        // The path of the clip the runtime's rows are duplicated from.
        std::string_view SourceClip;
        // The rows' scale, their pitch and where their values end, in the holder's units.
        float Scale;
        float Pitch;
        float RightEdge;
        // The page's own rows: each row's clips, its label first.
        std::array<std::array<std::string_view, 3>, 5> Stock;
        // How many of Stock there are.
        std::size_t StockCount;

        // The options page of the title menu.
        static const OptionLayout Title;
        // The options page of the pause menu.
        static const OptionLayout Pause;

        // The layout of page, case ignored as the front end's page names are, or null.
        static const OptionLayout* find(std::string_view page) noexcept;
    };
}
