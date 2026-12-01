#pragma once
#include <array>

namespace ui
{
    struct OptionLayout
    {
        const char *Page, *Holder, *FirstButton, *Anchor, *SourceClip;
        float Scale, Pitch, ValueColumn, FocusScale, StageX;
        struct Bar
        {
            float Box, Tick, Line, Scan;
        } Selector;
        std::array<const char*, 13> Stock;
        int BackdropDepth;
        static const OptionLayout Title, Pause;
        static const OptionLayout* find(const char* page);
    };
}
