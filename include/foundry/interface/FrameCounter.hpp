#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/MenuFont.hpp>

#include <foundry/GPointer.hpp>

#include <cstdint>

namespace runner
{
    class Presentation;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::interface
{
    // The frames shown a second, as bRunner counts them, in the screen's top left corner
    // while the setting asks: drawn with the game's 2D text, at the end of the 2D drawing
    // the front end does each frame, over everything else. On the title's thread.
    class FOUNDRY_API FrameCounter
    {
    public:
        // presentation may be null, where bRunner shows no frames: the counter is then
        // never placed.
        explicit FrameCounter(runner::Presentation* presentation) noexcept :
            m_Presentation(presentation)
        {
        }

        // Whether the counter was placed: where the game's code is as it expects.
        bool install(HookGroup& hooks);

        static void setShown(bool shown) noexcept;
        static bool shown() noexcept;

    private:
        // In title memory, where the game's text drawing reads them.
        struct Scratch
        {
            float Colour[4];
            std::uint16_t Text[24];
        };

        void draw();
        // Text, ASCII, into the scratch's text; false where it does not fit.
        bool write(std::string_view text) noexcept;

        runner::Presentation* m_Presentation;
        GPointer<Scratch> m_Scratch;
        // The rate the text shows, in tenths, so that it is written again only as it
        // changes.
        std::int32_t m_Shown = -1;
    };
}
