#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/options/OptionLayout.hpp>

#include <blackout/GPointer.hpp>

#include <span>
#include <vector>

namespace blackout::ui::options
{
    // The rows of a game options page with the runtime's entries after its own, scrolled
    // to keep the focused row within the page's window: as many rows as the title menu's
    // box shows, or the pause menu's rows down to its footer. Rows out of the window are
    // hidden.
    class BLACKOUT_API OptionsViewport
    {
    public:
        // Lays out holder's stock rows but those taken, by their index in layout's Stock,
        // and extra after them, but for extra's first leading, which go before them. False
        // where the page is not as layout has it.
        bool bind(GPointer<apt::CIH> holder, const OptionLayout& layout, std::span<const GPointer<apt::CIH>> extra, std::size_t leading, std::span<const std::size_t> taken = {});

        // Places the row of label where it will show once the focus moves to it, for the
        // movie's selector to move to it.
        void prepare(GPointer<apt::CIH> label);

        // Scrolls to the row of label, where it has one, and places every row.
        void place(GPointer<apt::CIH> label);

    private:
        struct Part
        {
            GPointer<apt::CIH> Clip;
            float Offset;
        };

        struct Row
        {
            GPointer<apt::CIH> Label;
            float Y;
            float Height;
            std::vector<Part> Parts;
            // A runtime entry, which takes the first stock row's place across and colour.
            bool Added = false;
            // Whether it was in the window: its clips are shown or hidden as it comes in or
            // goes out, and otherwise left as the movie has them, as it shows only one of
            // a setting's On and Off.
            bool Shown = true;
        };

        float offsetFor(const Row& row) const noexcept;

        std::vector<Row> m_Rows;
        GPointer<apt::CIH> m_Anchor;
        float m_Offset = 0.f;
        float m_Height = 0.f;
    };
}
