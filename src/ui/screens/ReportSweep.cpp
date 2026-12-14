#include <foundry/ui/screens/ReportSweep.hpp>

#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;

        /// One turn of a stroke around the report, relative to the occupied area.
        struct Turn
        {
            float Frame;                ///< ScoreNames time.
            Point At;                   ///< Fraction across and down the sheet.
            Curve Ease = Curve::Linear; ///< Motion from the preceding turn.
        };

        /// ResultsScreen.ScoreNames, depth 211. The vertical tick waits below the rating as it lands.
        constexpr Turn Vertical[] = {
            { 0, { 0, 0.12f } },
            { 5, { 0, 0 }, Curve::EaseIn },
            { 14, { 0.95f, 0 }, Curve::EaseIn },
            { 19, { 0.95f, 0.12f }, Curve::EaseIn },
            { 34, { 0.95f, 0.12f } },
            { 49, { 0.95f, 0.34f }, Curve::EaseOut },
            { 63, { 0, 0.34f }, Curve::EaseIn },
            { 79, { 0, 0.4f }, Curve::EaseIn },
            { 97, { 0.97f, 0.4f }, Curve::EaseIn },
            { 110, { 0.97f, 0.48f }, Curve::EaseOut },
            { 126, { 0, 0.48f } },
            { 144, { 0, 0.55f }, Curve::EaseOut },
            { 162, { 1, 0.55f }, Curve::EaseOut },
            { 173, { 1, 0.61f }, Curve::EaseIn },
            { 190, { 0, 0.61f }, Curve::EaseIn },
            { 205, { 0, 0.68f }, Curve::EaseOut },
            { 217, { 1, 0.68f }, Curve::EaseIn },
            { 235, { 1, 0.75f }, Curve::EaseIn },
            { 254, { 0, 0.8f }, Curve::EaseIn },
            { 267, { 0, 0.85f }, Curve::EaseIn },
            { 322, { 0, 0.85f } },
            { 335, { 1, 0.85f } },
            { 341, { 1, 0.75f }, Curve::EaseOut },
            { 353, { 1, 1 }, Curve::EaseIn },
            { 374, { 0, 1 }, Curve::EaseIn },
        };

        /// ResultsScreen.ScoreNames, depth 213. This tick crosses in the other direction.
        constexpr Turn Horizontal[] = {
            { 0, { 0, 0.13f } },
            { 14, { 0.94f, 0.13f }, Curve::EaseIn },
            { 19, { 0.94f, 0.13f } },
            { 25, { 0.94f, 0.19f }, Curve::EaseIn },
            { 42, { 0, 0.19f } },
            { 51, { 0, 0.24f }, Curve::EaseOut },
            { 66, { 1, 0.24f }, Curve::EaseIn },
            { 81, { 1, 0.33f }, Curve::EaseOut },
            { 95, { 0, 0.33f }, Curve::EaseOut },
            { 111, { 0, 0.4f }, Curve::EaseIn },
            { 127, { 1, 0.4f }, Curve::EaseOut },
            { 143, { 1, 0.46f }, Curve::EaseIn },
            { 159, { 0, 0.46f }, Curve::EaseIn },
            { 171, { 0, 0.52f }, Curve::EaseOut },
            { 188, { 1, 0.52f }, Curve::EaseOut },
            { 202, { 1, 0.59f }, Curve::EaseIn },
            { 219, { 0, 0.59f }, Curve::EaseOut },
            { 236, { 0, 0.66f }, Curve::EaseOut },
            { 252, { 1, 0.66f }, Curve::EaseOut },
            { 258, { 1, 0.74f }, Curve::EaseOut },
            { 281, { 0, 0.74f }, Curve::EaseOut },
            { 322, { 0, 0.74f } },
            { 335, { 1, 0.74f } },
            { 341, { 1, 0.74f } },
            { 358, { 0, 0.74f }, Curve::EaseOut },
            { 374, { 0, 1 }, Curve::EaseOut },
        };

        /// ResultsEasy.ScoreNames, depth 111. Easy scans all objectives in one movement.
        constexpr Turn ShortVertical[] = {
            { 0, { 0, 0.12f } },
            { 5, { 0, 0 }, Curve::EaseIn },
            { 14, { 0.95f, 0 }, Curve::EaseIn },
            { 19, { 0.95f, 0.12f }, Curve::EaseIn },
            { 48, { 0.95f, 0.12f } },
            { 69, { 0.95f, 0.85f }, Curve::EaseIn },
            { 98, { 0.95f, 0.85f } },
            { 114, { 0, 0.85f }, Curve::EaseOut },
            { 124, { 0, 1 }, Curve::EaseOut },
            { 142, { 1, 1 }, Curve::EaseOut },
        };

        /// ResultsEasy.ScoreNames, depth 113.
        constexpr Turn ShortHorizontal[] = {
            { 0, { 0, 0.13f } },
            { 14, { 0.94f, 0.13f }, Curve::EaseIn },
            { 19, { 0.94f, 0.13f } },
            { 25, { 0.94f, 0.19f }, Curve::EaseIn },
            { 44, { 0, 0.19f }, Curve::EaseIn },
            { 65, { 0, 0.74f }, Curve::EaseOut },
            { 95, { 0, 0.74f } },
            { 111, { 1, 0.75f }, Curve::EaseOut },
            { 119, { 1, 0.75f } },
            { 134, { 1, 1 }, Curve::EaseIn },
        };

        /// Draws one stroke just outside the occupied bounds at each turn.
        /// @param painter Score sheet recorder.
        /// @param size Measured sheet dimensions.
        /// @param stroke Width and height of the stroke.
        /// @param path Turns in time order, beginning at zero.
        /// @param frame Current nonnegative frame.
        /// @param ink Modulation including the final blink.
        void Trace(Painter& painter, Point size, Point stroke, std::span<const Turn> path, float frame, Colour ink)
        {
            const auto next = std::ranges::upper_bound(path, frame, {}, &Turn::Frame);
            const auto& start = *std::prev(next);
            Point at = start.At;
            if (next != path.end())
            {
                const float progress = (frame - start.Frame) / (next->Frame - start.Frame);
                at = at + (next->At - at) * Eased(next->Ease, progress);
            }
            painter.Rectangle({ (size.X + stroke.X) * at.X - stroke.X, (size.Y + stroke.Y) * at.Y - stroke.Y, stroke.X, stroke.Y }, ink);
        }
    }

    void ReportSweep::Draw(scene::Painter& painter, scene::Point size) const
    {
        const float blink = Frame - (Easy ? 143.f : 375.f);
        if (Frame < 0.f || blink >= 4.f)
        {
            return;
        }
        const bool dim = blink >= 0.f && std::fmod(blink, 2.f) < 1.f;
        const float minimum = Easy ? 0.f : 0.3f;
        const auto ink = Faded(Shaded, dim ? minimum : 1.f);
        Trace(painter, size, { 2.f, 10.f }, Easy ? std::span<const Turn>(ShortVertical) : std::span<const Turn>(Vertical), Frame, ink);
        Trace(painter, size, { 10.f, 2.f }, Easy ? std::span<const Turn>(ShortHorizontal) : std::span<const Turn>(Horizontal), Frame, ink);
    }
}
