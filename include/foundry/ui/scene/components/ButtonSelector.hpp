#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <optional>

namespace foundry::ui::scene
{
    class Painter;

    // The front end's selector, which marks the button in focus: a translucent box, as high
    // as its node's slot, a bar standing at each of its ends, and a line running out from
    // each end to the slot's edge, never past it, as the movies' ButtonSelector draws them.
    // It opens over the movie's frames 1 to 9, as its Clip keys them: the box grows from its
    // centre and fades in, the bars slide out to its ends, and the lines close in from
    // across it to run out from them. Its shape follows its slot's, whatever the size; the
    // bars and lines keep their thickness.
    struct FOUNDRY_API ButtonSelector
    {
        // Whose opening it plays: PRESS START's own ButtonSelector, or the menus', common's
        // Button_Selector_Animation, whose Scan flashes over its box.
        enum class Clip : std::uint8_t
        {
            PressStart,
            Menu
        };

        // The frame it shows it open whole at; frame 0 shows nothing.
        static constexpr float OpenFrame = 9.f;
        // The Scan's frames, from its first, which shows nothing, to its last.
        static constexpr float ScanFrames = 10.f;

        Clip Movie = Clip::PressStart;
        // Of the movie's opening, 0 to OpenFrame; between two frames, it is drawn between
        // them.
        float Frame = OpenFrame;
        // Of the Scan's flash, played over the open box as the focus moves, 0 to ScanFrames:
        // 0 and ScanFrames show nothing. The menus' clip only.
        float Scan = 0.f;
        Colour Box = rgba(0, 0, 0, 0x7F);
        Colour Lines = { 1.f, 1.f, 1.f, 1.f };
        // The box's width, open; where unset, the slot's, which leaves the lines none.
        std::optional<float> BoxWidth;
        // Where the box, open, starts from the slot's left; where unset, it is centred.
        std::optional<float> BoxLeft;
        // Where set, with BoxLeft, the box runs to this far from the slot's right instead,
        // its width following the slot's, never under BoxWidth, as the menus' selector is
        // fitted to the display.
        std::optional<float> BoxRight;
        // PRESS START's shape, 9 by 8, a quarter of it across for the bars and down for the
        // lines; the menus' is 8 by 8, its bars 2 wide.
        float BarWidth = 2.25f;
        float LineThickness = 2.f;

        void draw(Painter& painter, Point size) const;
    };
}
