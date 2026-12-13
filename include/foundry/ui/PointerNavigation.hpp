#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/FocusGraph.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace foundry::ui
{
    class ClipGeometry;

    // The mouse over the menu: hovering a button moves the focus to it, press by press as
    // the pad would; clicking one confirms it, clicking a value or a row's arrows chooses
    // it, dragging a slider steps it, and the wheel moves up and down. Coordinates are the
    // stage's. On the title's thread, from the front end's update.
    class FOUNDRY_API PointerNavigation
    {
    public:
        // How far right of its own place a clip is drawn, in stage units.
        using DrawnOffset = std::function<float(GPointer<const apt::CIH>)>;

        void Reset() noexcept;

        // Where the menu is drawn away from its own place; before the title runs.
        void SetDrawnOffset(DrawnOffset offset)
        {
            drawnOffset = std::move(offset);
        }

        // The press to give the menu this frame. padActive, the pad pressed something.
        black::MenuInput Update(ClipGeometry& geometry, float x, float y, bool down, bool click, std::int32_t wheel, bool padActive);

    private:
        struct Target
        {
            GPointer<apt::Value> Button;
            GPointer<apt::Value> Choices;
            GPointer<apt::Value> Value;
            black::MenuInput Action = black::MenuInput::None;
        };

        static Target Hit(ClipGeometry& geometry, const DrawnOffset& drawn, const FocusGraph& buttons, float x, float y, bool click);
        black::MenuInput Advance(const FocusGraph& buttons);

        GPointer<apt::Value> list;
        float previousX = 0.f;
        float previousY = 0.f;
        Target target;
        DrawnOffset drawnOffset;
    };
}
