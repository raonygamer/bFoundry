#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>

namespace runner
{
    class Presentation;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::interface
{
    class GameCanvas;

    // The frames shown a second, as bRunner counts them, in the screen's top left corner
    // while the setting asks: drawn through the game canvas, in a pass of its own, at the
    // frame's end over everything else, the scenes included. On the title's thread.
    class FOUNDRY_API FrameCounter
    {
    public:
        // presentation may be null, where bRunner shows no frames: the counter is then
        // never placed.
        explicit FrameCounter(runner::Presentation* presentation) noexcept :
            m_Presentation(presentation)
        {
        }

        // Whether the counter was placed: where the frame's end is hooked. canvas outlives
        // it.
        bool install(ui::FrameEnd& frameEnd, GameCanvas& canvas);

        static void setShown(bool shown) noexcept;
        static bool shown() noexcept;

    private:
        void draw();

        runner::Presentation* m_Presentation;
        GameCanvas* m_Canvas = nullptr;
        // The rate the text shows, in tenths, so that it is written again only as it
        // changes.
        std::int32_t m_Shown = -1;
        std::string m_Text;
    };
}
