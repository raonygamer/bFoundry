#include <foundry/ui/scene/components/ButtonSelector.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace foundry::ui::scene
{
    namespace
    {
        // A frame of the opening, as the movie's ButtonSelector keys it, its matrices taken
        // as parts of the open selector: the box's size, of the slot's; its opacity, of its
        // colour's; where the bars stand from the centre, of the half width, and their
        // height, of the open bars'; where the lines start from the centre, of the half
        // width, and how far past the box's end they run, of the way to the slot's edge; and
        // the bars' and lines' opacity.
        struct Key
        {
            float BoxWidth, BoxHeight, BoxOpacity;
            float BarAt, BarHeight;
            float LineFrom, LineTo;
            float Opacity;
        };

        constexpr std::array<Key, 10> Keys = { {
            { 0.0714f, 0.1154f, 0.f, 0.08f, 0.3077f, 0.3939f, 0.262f, 0.f },
            { 0.0714f, 0.1154f, 0.f, 0.0514f, 0.3077f, -0.0107f, 1.0463f, 0.f },
            { 0.2386f, 0.2746f, 0.1732f, 0.2737f, 0.4698f, 0.2276f, 1.0392f, 0.2314f },
            { 0.3907f, 0.42f, 0.3386f, 0.4663f, 0.6105f, 0.4326f, 1.0291f, 0.4353f },
            { 0.5286f, 0.5504f, 0.4882f, 0.6294f, 0.7295f, 0.6062f, 1.0208f, 0.6078f },
            { 0.6514f, 0.6681f, 0.622f, 0.7629f, 0.8271f, 0.748f, 1.0134f, 0.749f },
            { 0.7607f, 0.7719f, 0.7402f, 0.8666f, 0.9028f, 0.8585f, 1.0081f, 0.8588f },
            { 0.855f, 0.8619f, 0.8425f, 0.9407f, 0.9566f, 0.9375f, 1.0047f, 0.9373f },
            { 0.935f, 0.9381f, 0.9291f, 0.9851f, 0.9892f, 0.9846f, 1.0018f, 0.9843f },
            { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f },
        } };

        float mix(float from, float to, float u) noexcept
        {
            return from + (to - from) * u;
        }

        Key at(float frame) noexcept
        {
            frame = std::clamp(frame, 0.f, ButtonSelector::OpenFrame);
            const auto index = static_cast<std::size_t>(frame);
            if (index + 1 >= Keys.size())
            {
                return Keys.back();
            }
            const Key& from = Keys[index];
            const Key& to = Keys[index + 1];
            const float u = frame - static_cast<float>(index);
            return { mix(from.BoxWidth, to.BoxWidth, u), mix(from.BoxHeight, to.BoxHeight, u), mix(from.BoxOpacity, to.BoxOpacity, u), mix(from.BarAt, to.BarAt, u), mix(from.BarHeight, to.BarHeight, u), mix(from.LineFrom, to.LineFrom, u), mix(from.LineTo, to.LineTo, u), mix(from.Opacity, to.Opacity, u) };
        }

        Rect between(float left, float right, float top, float bottom) noexcept
        {
            return { std::min(left, right), std::min(top, bottom), std::abs(right - left), std::abs(bottom - top) };
        }
    }

    void ButtonSelector::draw(Painter& painter, Point size) const
    {
        const Key shown = at(Frame);
        const Point centre = { size.X / 2.f, size.Y / 2.f };
        const Point half = { std::min(BoxWidth.value_or(size.X), size.X) / 2.f, centre.Y };
        painter.rectangle({ centre.X - half.X * shown.BoxWidth, centre.Y - half.Y * shown.BoxHeight, 2.f * half.X * shown.BoxWidth, size.Y * shown.BoxHeight }, faded(Box, shown.BoxOpacity));

        const Colour lines = faded(Lines, shown.Opacity);
        const float barTop = centre.Y - half.Y * shown.BarHeight;
        const float barBottom = centre.Y + half.Y * shown.BarHeight;
        const float lineTop = centre.Y - LineThickness / 2.f;
        for (const float side : { -1.f, 1.f })
        {
            const float bar = centre.X + side * half.X * shown.BarAt;
            painter.rectangle(between(bar - BarWidth / 2.f, bar + BarWidth / 2.f, barTop, barBottom), lines);
            const float from = centre.X + side * half.X * shown.LineFrom;
            // The movie's lines run past their length as they open; they stop at the slot's
            // edge.
            const float to = centre.X + side * std::min(half.X + (centre.X - half.X) * shown.LineTo, centre.X);
            painter.rectangle(between(from, to, lineTop, lineTop + LineThickness), lines);
        }
    }
}
