#pragma once
#include "RowReveal.hpp"

namespace ui
{
    class MenuAnimation
    {
    public:
        static void invalidateLayout();
        static bool publish(const blackout::ModAPI& api);

    private:
        void layout(const blackout::MenuFrame& frame, const blackout::MenuRowLayout& layout);
        void collectButtons(const blackout::MenuFrame& frame, ClipHandle holder);
        std::vector<std::uint32_t> m_Buttons;
        std::vector<ClipHandle> m_Rows;
        static bool s_PendingLayout;
        RowReveal m_Reveal;
    };
}
