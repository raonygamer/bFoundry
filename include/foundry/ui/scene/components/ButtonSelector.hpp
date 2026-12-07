#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;

    // The front end's selector, which marks the button in focus: a translucent box over its
    // node's slot, a bar standing at each of its ends, and a line running out from each end,
    // as the movies' ButtonSelector draws them. It opens over the movie's frames 1 to 9: the
    // box grows from its centre and fades in, the bars slide out to its ends, and the lines
    // close in from across it to run out from them. Its shape follows its slot's, whatever
    // the size; the bars and lines keep their thickness and the lines their length; the bars stand as high as the box.
    struct FOUNDRY_API ButtonSelector
    {
        // The frame it shows it open whole at; frame 0 shows nothing.
        static constexpr float OpenFrame = 9.f;

        // Of the movie's opening, 0 to OpenFrame; between two frames, it is drawn between
        // them.
        float Frame = OpenFrame;
        Colour Box = rgba(0, 0, 0, 0x7F);
        Colour Lines = { 1.f, 1.f, 1.f, 1.f };
        // How far each line runs out from the box's end, open.
        float LineLength = 78.f;
        // The movie's shape, 9 by 8, a quarter of it across for the bars and down for the
        // lines.
        float BarWidth = 2.25f;
        float LineThickness = 2.f;

        void draw(Painter& painter, Point size) const;
    };
}
