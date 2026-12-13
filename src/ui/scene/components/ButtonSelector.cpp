#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace foundry::ui::scene
{
    static_assert(DrawingComponent<ButtonSelector>, "ButtonSelector must draw its node: NodeTree finds it by these member functions' names");

    namespace
    {
        /// Normalized geometry and opacity for one authored frame of the selector opening.
        struct Key
        {
            float BoxWidth, ///< Fraction of open width.
                BoxHeight,  ///< Fraction of open height.
                BoxOpacity; ///< Multiplier on box alpha.
            float BarAt,    ///< Distance from centre in half-widths.
                BarHeight;  ///< Fraction of open bar height.
            float LeftFrom, ///< Left stroke start in half-widths from centre.
                LeftTo,     ///< Reach across the left gap beyond the box.
                RightFrom,  ///< Right stroke start in half-widths from centre.
                RightTo;    ///< Reach across the right gap beyond the box.
            float Opacity;  ///< Common fade for both bars and lines.
        };

        /// Frames zero through nine of a selector opening.
        using Keys = std::array<Key, 10>;

        /// Symmetric opening for the start prompt.
        ///
        /// @note FEMain's PressStart ButtonSelector (ch13) has a 350-unit box and equal lines.
        constexpr Keys PressStartKeys = { {
            { 0.0714f, 0.1154f, 0.f, 0.08f, 0.3077f, 0.3939f, 0.262f, 0.3939f, 0.262f, 0.f },
            { 0.0714f, 0.1154f, 0.f, 0.0514f, 0.3077f, -0.0107f, 1.0463f, -0.0107f, 1.0463f, 0.f },
            { 0.2386f, 0.2746f, 0.1732f, 0.2737f, 0.4698f, 0.2276f, 1.0392f, 0.2276f, 1.0392f, 0.2314f },
            { 0.3907f, 0.42f, 0.3386f, 0.4663f, 0.6105f, 0.4326f, 1.0291f, 0.4326f, 1.0291f, 0.4353f },
            { 0.5286f, 0.5504f, 0.4882f, 0.6294f, 0.7295f, 0.6062f, 1.0208f, 0.6062f, 1.0208f, 0.6078f },
            { 0.6514f, 0.6681f, 0.622f, 0.7629f, 0.8271f, 0.748f, 1.0134f, 0.748f, 1.0134f, 0.749f },
            { 0.7607f, 0.7719f, 0.7402f, 0.8666f, 0.9028f, 0.8585f, 1.0081f, 0.8585f, 1.0081f, 0.8588f },
            { 0.855f, 0.8619f, 0.8425f, 0.9407f, 0.9566f, 0.9375f, 1.0047f, 0.9375f, 1.0047f, 0.9373f },
            { 0.935f, 0.9381f, 0.9291f, 0.9851f, 0.9892f, 0.9846f, 1.0018f, 0.9846f, 1.0018f, 0.9843f },
            { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f },
        } };

        /// Independent left and right strokes of the standard opening.
        ///
        /// @note Common's Button_Selector_Animation (ch101) has a 250-unit box, a 45-unit left stroke and a
        ///       400-unit right stroke. Frame 1 spans the box at full opacity before a faint frame 2.
        constexpr Keys MenuKeys = { {
            { 0.1f, 0.1154f, 0.f, 0.112f, 0.3077f, 1.024f, 0.6222f, 0.104f, 0.22f, 0.f },
            { 0.1f, 0.1154f, 0.f, 0.072f, 0.3077f, 0.104f, 1.0667f, 0.104f, 1.f, 1.f },
            { 0.262f, 0.2746f, 0.1732f, 0.2896f, 0.4698f, 0.3142f, 1.0517f, 0.3034f, 0.9967f, 0.2314f },
            { 0.409f, 0.42f, 0.3386f, 0.478f, 0.6105f, 0.496f, 1.0376f, 0.4856f, 0.9968f, 0.4353f },
            { 0.543f, 0.5504f, 0.4882f, 0.6376f, 0.7295f, 0.6495f, 1.0248f, 0.6406f, 0.9971f, 0.6078f },
            { 0.662f, 0.6681f, 0.622f, 0.768f, 0.8271f, 0.7758f, 1.0161f, 0.7668f, 0.9971f, 0.749f },
            { 0.768f, 0.7719f, 0.7402f, 0.8696f, 0.9028f, 0.8741f, 1.0097f, 0.865f, 0.9972f, 0.8588f },
            { 0.859f, 0.8619f, 0.8425f, 0.942f, 0.9566f, 0.944f, 1.0044f, 0.9348f, 0.9971f, 0.9373f },
            { 0.937f, 0.9381f, 0.9291f, 0.9856f, 0.9892f, 0.986f, 1.0011f, 0.9774f, 0.9973f, 0.9843f },
            { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f },
        } };

        /// First visible key on a menu page.
        ///
        /// @note BLACK skips the opaque frame 1 and brightens from frame 2.
        constexpr float MenuFirstShown = 2.f;

        /// White flash alpha per frame.
        ///
        /// @note The open menu selector's Scan (ch100) spans the box width and bar height, one unit to the left.
        constexpr std::array<float, 11> ScanOpacityFrames = { 0.f, 0.f, 0.f, 0.f, 0.f, 0x59 / 255.f, 0xAC / 255.f, 1.f, 0xAA / 255.f, 0x54 / 255.f, 0.f };
        constexpr float ScanLeft = -1.f; ///< Horizontal displacement from the open box in movie units.

        /// Blends one key channel.
        ///
        /// @param from Initial sample.
        /// @param to Following sample.
        /// @param u Progress between samples.
        /// @return Linearly interpolated value.
        float Mix(float from, float to, float u) noexcept
        {
            return from + (to - from) * u;
        }

        /// Chooses the opening timeline.
        ///
        /// @param clip Source movie.
        /// @return View into the static frame table.
        std::span<const Key> KeysOf(ButtonSelector::Clip clip) noexcept
        {
            return clip == ButtonSelector::Clip::Menu ? std::span<const Key>(MenuKeys) : std::span<const Key>(PressStartKeys);
        }

        /// Samples the opening between frames.
        ///
        /// @param clip Source movie.
        /// @param frame Fractional opening frame.
        /// @return Interpolated pose, hidden before the first displayed key and held open past the end.
        Key At(ButtonSelector::Clip clip, float frame) noexcept
        {
            const std::span<const Key> keys = KeysOf(clip);
            if (clip == ButtonSelector::Clip::Menu && frame < MenuFirstShown)
            {
                return keys.front();
            }
            frame = std::clamp(frame, 0.f, ButtonSelector::OpenFrame);
            const auto index = static_cast<std::size_t>(frame);
            if (index + 1 >= keys.size())
            {
                return keys.back();
            }
            const Key& from = keys[index];
            const Key& to = keys[index + 1];
            const float u = frame - static_cast<float>(index);
            return { Mix(from.BoxWidth, to.BoxWidth, u), Mix(from.BoxHeight, to.BoxHeight, u), Mix(from.BoxOpacity, to.BoxOpacity, u), Mix(from.BarAt, to.BarAt, u), Mix(from.BarHeight, to.BarHeight, u), Mix(from.LeftFrom, to.LeftFrom, u), Mix(from.LeftTo, to.LeftTo, u), Mix(from.RightFrom, to.RightFrom, u), Mix(from.RightTo, to.RightTo, u), Mix(from.Opacity, to.Opacity, u) };
        }

        /// Samples the focus flash between keys.
        ///
        /// @param frame Fractional scan frame.
        /// @return Interpolated alpha, zero outside the flash.
        float ScanOpacity(float frame) noexcept
        {
            frame = std::clamp(frame, 0.f, ButtonSelector::ScanFrames);
            const auto index = std::min(static_cast<std::size_t>(frame), ScanOpacityFrames.size() - 2);
            return Mix(ScanOpacityFrames[index], ScanOpacityFrames[index + 1], frame - static_cast<float>(index));
        }

        /// Normalizes possibly reversed endpoints.
        ///
        /// @param left First horizontal edge.
        /// @param right Second horizontal edge.
        /// @param top First vertical edge.
        /// @param bottom Second vertical edge.
        /// @return Rectangle with nonnegative size.
        Rect Between(float left, float right, float top, float bottom) noexcept
        {
            return { std::min(left, right), std::min(top, bottom), std::abs(right - left), std::abs(bottom - top) };
        }
    }

    void ButtonSelector::Draw(Painter& painter, Point size) const
    {
        const Key shown = At(Movie, Frame);
        const float boxWidth = std::min(BoxWidth.value_or(size.X), size.X);
        const float boxLeft = std::clamp(BoxLeft.value_or((size.X - boxWidth) / 2.f), 0.f, size.X - boxWidth);
        const Point half = { boxWidth / 2.f, size.Y / 2.f };
        const Point centre = { boxLeft + half.X, half.Y };
        painter.Rectangle({ centre.X - half.X * shown.BoxWidth, centre.Y - half.Y * shown.BoxHeight, 2.f * half.X * shown.BoxWidth, size.Y * shown.BoxHeight }, Faded(Box, shown.BoxOpacity));

        const Colour lines = Faded(Lines, shown.Opacity);
        const float barTop = centre.Y - half.Y * shown.BarHeight;
        const float barBottom = centre.Y + half.Y * shown.BarHeight;
        const float lineTop = centre.Y - LineThickness / 2.f;
        for (const float side : { -1.f, 1.f })
        {
            const bool left = side < 0.f;
            const float bar = centre.X + side * half.X * shown.BarAt;
            painter.Rectangle(Between(bar - BarWidth / 2.f, bar + BarWidth / 2.f, barTop, barBottom), lines);
            // From the box's end to the slot's edge on this side.
            const float gap = left ? boxLeft : size.X - boxLeft - boxWidth;
            const float from = centre.X + side * half.X * (left ? shown.LeftFrom : shown.RightFrom);
            // The movie's lines run past their length as they open; they stop at the slot's
            // edge.
            const float to = centre.X + side * std::min(half.X + gap * (left ? shown.LeftTo : shown.RightTo), half.X + gap);
            painter.Rectangle(Between(from, to, lineTop, lineTop + LineThickness), lines);
        }

        // The Scan is the open selector's.
        if (Movie == Clip::Menu && Frame >= OpenFrame && Scan > 0.f)
        {
            painter.Rectangle({ boxLeft + ScanLeft, 0.f, boxWidth, size.Y }, Faded(Lines, ScanOpacity(Scan)));
        }
    }
}
