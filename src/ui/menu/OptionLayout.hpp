#pragma once
#include <array>
#include <blackout/MenuPage.hpp>

namespace ui
{
    struct OptionLayout
    {
        std::uint32_t buttonFor(const blackout::MenuScript& script, const char* name, std::uint32_t label) const;
        const char *Page, *Holder, *FirstButton, *Anchor, *SourceClip;
        float Scale, Pitch, RightEdge;
        std::array<const char*, 13> Stock;
        int BackdropDepth;
        static const OptionLayout Title, Pause;
        static const OptionLayout* find(const char* page);
    };
}
