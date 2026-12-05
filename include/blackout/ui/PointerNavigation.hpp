#pragma once

#include <blackout/Export.hpp>

#include <blackout/ui/FocusGraph.hpp>

#include <cstdint>

namespace blackout::ui
{
    class ClipGeometry;

    // The mouse over the menu: hovering a button moves the focus to it, press by press as
    // the pad would; clicking one confirms it, clicking a value or a row's arrows chooses
    // it, dragging a slider steps it, and the wheel moves up and down. Coordinates are the
    // stage's. On the title's thread, from the front end's update.
    class BLACKOUT_API PointerNavigation
    {
    public:
        void reset() noexcept;

        // The press to give the menu this frame. padActive, the pad pressed something.
        fixes::layout::MenuInput update(ClipGeometry& geometry, float x, float y, bool down, bool click, std::int32_t wheel, bool padActive);

    private:
        struct Target
        {
            GPointer<apt::Value> Button;
            GPointer<apt::Value> Choices;
            GPointer<apt::Value> Value;
            fixes::layout::MenuInput Action = fixes::layout::MenuInput::None;
        };

        static Target hit(ClipGeometry& geometry, const FocusGraph& buttons, float x, float y, bool click);
        fixes::layout::MenuInput advance(const FocusGraph& buttons);

        GPointer<apt::Value> m_List;
        float m_PreviousX = 0.f;
        float m_PreviousY = 0.f;
        Target m_Target;
    };
}
