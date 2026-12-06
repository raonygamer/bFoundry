#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>

#include <cstdint>

namespace foundry::ui::widgets
{
    // Lays the widget's shown children out one after another along an axis: it sets their
    // positions, anchors and pivots, and their sizes across the axis where it stretches them.
    class FOUNDRY_API StackLayout : public Component
    {
    public:
        enum class Axis : std::uint8_t
        {
            Vertical,
            Horizontal
        };

        // Across the axis.
        enum class Alignment : std::uint8_t
        {
            Start,
            Centre,
            End,
            Stretch
        };

        explicit StackLayout(Axis axis = Axis::Vertical, float spacing = 0.f) noexcept :
            Direction(axis),
            Spacing(spacing)
        {
        }

        Axis Direction;
        float Spacing;
        // Inside the widget, on each side: X left and right, Y top and bottom.
        scene::Point Padding;
        Alignment Align = Alignment::Start;
        // Sizes the widget to its children, along the axis and, unless it stretches them,
        // across it.
        bool Fit = false;

    protected:
        void layout() override;
    };
}
