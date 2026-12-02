#pragma once
#include "FocusGraph.hpp"

namespace ui
{
    class PointerNavigation
    {
    public:
        void reset();
        blackout::menu::Command update(const blackout::MovieInputFrame& frame, float x, float y, bool down, bool click, int wheel, bool padActive);

    private:
        struct Target
        {
            std::uint32_t Button{}, Choices{}, Value{};
            blackout::menu::Command Action{};
        };

        std::uint32_t m_List{};
        float m_PreviousX{}, m_PreviousY{};
        Target m_Target{};
        static Target hit(const blackout::MovieInputFrame& frame, const FocusGraph& buttons, float x, float y, bool click);
        blackout::menu::Command advance(const blackout::MovieInputFrame& frame, const FocusGraph& buttons);
    };
}
