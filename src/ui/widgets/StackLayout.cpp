#include <foundry/ui/widgets/StackLayout.hpp>

#include <foundry/ui/widgets/Widget.hpp>

#include <algorithm>

namespace foundry::ui::widgets
{
    void StackLayout::layout()
    {
        Widget& owner = widget();
        const bool vertical = Direction == Axis::Vertical;
        // Along and across the axis, as the X and Y of a point.
        const auto along = [vertical](scene::Point point)
        {
            return vertical ? point.Y : point.X;
        };
        const auto across = [vertical](scene::Point point)
        {
            return vertical ? point.X : point.Y;
        };
        const auto make = [vertical](float alongValue, float acrossValue)
        {
            return vertical ? scene::Point{ acrossValue, alongValue } : scene::Point{ alongValue, acrossValue };
        };
        const float inner = across(owner.Size) - 2.f * across(Padding);
        float cursor = along(Padding);
        float widest = 0.f;
        bool first = true;
        for (std::size_t index = 0; index < owner.childCount(); ++index)
        {
            Widget& child = owner.child(index);
            if (!child.Visible || child.destroyed())
            {
                continue;
            }
            if (!first)
            {
                cursor += Spacing;
            }
            first = false;
            if (Align == Alignment::Stretch)
            {
                child.Size = make(along(child.Size), inner);
            }
            const float room = inner - across(child.Size);
            const float offset = Align == Alignment::Centre ? room * 0.5f : Align == Alignment::End ? room
                                                                                                    : 0.f;
            child.Anchor = {};
            child.Pivot = {};
            child.Position = make(cursor, across(Padding) + offset);
            cursor += along(child.Size);
            widest = std::max(widest, across(child.Size));
        }
        if (Fit)
        {
            const float length = cursor + along(Padding);
            const float breadth = Align == Alignment::Stretch ? across(owner.Size) : widest + 2.f * across(Padding);
            owner.Size = make(length, breadth);
        }
    }
}
