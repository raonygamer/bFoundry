#include <foundry/ui/screens/MissionMap.hpp>

#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;

        /// Source regions of the stitched map. These are texture coordinates independent of UI scale.
        struct Location
        {
            Point Origin; ///< Crop in the 1792 by 768 MapBG mosaic.
            Point Target; ///< Centre of the marked area in that same mosaic.
        };

        /// Stationary frames 0, 14, 29, 44, 59, 74, 89 and 104 of MissionModeSelect.Map.
        constexpr std::array<Location, MissionMap::Count> Locations = { {
            { { 5.f, 2.f }, { 101.5f, 125.6f } },
            { { 338.f, 2.f }, { 432.5f, 186.65f } },
            { { 679.f, 172.5f }, { 780.5f, 392.15f } },
            { { 958.f, 281.f }, { 1056.05f, 527.7f } },
            { { 1046.5f, 2.f }, { 1181.f, 118.6f } },
            { { 1221.5f, 188.f }, { 1343.f, 355.6f } },
            { { 1485.f, 79.5f }, { 1639.5f, 324.15f } },
            { { 1530.f, 157.f }, { 1680.5f, 354.6f } },
        } };
        constexpr float PanFrames = 15.f;       ///< Spacing between the map's stop frames.
        constexpr float Side = 100.f;           ///< Width and height of the acquisition box.
        constexpr float Stroke = 2.f;           ///< Thickness of the tracer and its ticks.
        constexpr float Tick = 10.f;            ///< Length of the two leading strokes.
        constexpr float TickGap = 2.f * Stroke; ///< Clearance beyond the completed outline.
        constexpr float Square = 16.f;          ///< Size of the blinking position marker.
        constexpr float TraceFrames = 57.f;     ///< Frame exposing the finished grid.
        constexpr float ScanFrames = 155.f;     ///< Local target highlight cycle.
        constexpr float SweepFrames = 200.f;    ///< Map.ScanAnim cycle.

        /// Evaluates a normalized interval on the menu clock.
        /// @param frame Current movie time.
        /// @param start First frame of the interval.
        /// @param end Last frame of the interval.
        /// @return Fraction of the interval, clamped at both ends.
        float Progress(float frame, float start, float end) noexcept
        {
            return std::clamp((frame - start) / (end - start), 0.f, 1.f);
        }

        /// Locates the travelling square next to the bottom left corner of a target.
        /// @param location Selected photograph.
        /// @return Centre in aperture units.
        Point MarkerCentre(const Location& location) noexcept
        {
            return location.Target - location.Origin + Point{ -Side * 0.5f - Square * 0.5f + Stroke, Side * 0.5f + Square * 0.5f - Stroke };
        }

        /// Draws the blinking and travelling ticks of MissionModeSelect's Point sprite.
        /// @param painter Map painter.
        /// @param corner Upper left of the target.
        /// @param frame Frames since arrival.
        void DrawTicks(Painter& painter, Point corner, float frame)
        {
            if (frame < 6.f)
            {
                return;
            }
            // The square meets the inside edges of the two strokes at the lower left.
            // Point's two leading ticks start one tick length from the corner, then
            // finish two stroke widths beyond the far edges before they blink.
            constexpr float Finish = Side + TickGap;
            float lead = 0.f;
            float alpha = 1.f;
            if (frame < 34.f || frame >= TraceFrames)
            {
                const bool finished = frame >= TraceFrames;
                const float phase = std::fmod(frame - (finished ? TraceFrames : 6.f), 9.f);
                if (phase >= 5.f)
                {
                    return;
                }
                alpha = std::max(0.f, 1.f - 0.225f * phase);
                lead = finished ? Finish : Tick;
            }
            else if (frame < 38.f)
            {
                lead = Tick * (1.f - Progress(frame, 34.f, 38.f));
            }
            else
            {
                lead = Finish * Eased(Curve::EaseOut, Progress(frame, 38.f, 45.f));
            }

            const float across = (Side - Stroke) * Eased(Curve::EaseOut, Progress(frame, 47.f, 56.f));
            const Point start = { corner.X, corner.Y + Side };
            const Colour ink = Faded(Shaded, alpha);
            painter.Rectangle({ start.X + across, start.Y - lead - Tick, Stroke, Tick }, ink);
            painter.Rectangle({ start.X + lead, start.Y - across - Stroke, Tick, Stroke }, ink);
        }

        /// Paints a texture region in map space without changing the next drawing command's origin.
        ///
        /// @param painter Active scene painter.
        /// @param texture Borrowed texture page.
        /// @param at Upper left corner in the photograph.
        /// @param size Display extent.
        /// @param uv Region of the page.
        /// @param tint Pre-ramp modulation.
        void Blit(Painter& painter, std::uint32_t texture, Point at, Point size, Rect uv = { 0.f, 0.f, 1.f, 1.f }, Colour tint = Shaded)
        {
            const auto previous = painter.GetTransform();
            painter.SetTransform(previous * Affine::Translation(at));
            const Image image = { .ID = texture, .UV = uv, .Tint = tint };
            image.Draw(painter, size);
            painter.SetTransform(previous);
        }
    }

    std::optional<MissionMap> MissionMap::Load()
    {
        MissionMap map;
        for (std::size_t i = 0; i < map.tiles.size(); ++i)
        {
            const auto page = static_cast<std::uint32_t>(map.tiles.size() - 1 - i);
            map.tiles[i] = TexturePage("map", page);
            if (!map.tiles[i])
            {
                return {};
            }
        }
        map.scan = TexturePage("map", 10);
        map.codes = TexturePage("common", 0);
        return map;
    }

    void MissionMap::Select(unsigned level, bool animate) noexcept
    {
        if (level >= Locations.size())
        {
            return;
        }
        // Map changes photographs under black at frames 6 and 203. The other moves pan.
        const bool forward = mission == 0 && level == 1;
        const bool backward = mission == 1 && level == 0;
        blackout = 0.f;
        if (animate && (forward || backward))
        {
            blackout = forward ? 5.f : 8.f;
        }
        mission = level;
        from = origin;
        markerFrom = marker;
        initialBrightness = brightness;
        pan = 0.f;
        duration = animate ? PanFrames : 0.f;
        if (animate && forward)
        {
            duration -= 1.f;
        }
        trace = 0.f;
        highlight = 0.f;
        if (!animate)
        {
            origin = Locations[level].Origin;
            marker = MarkerCentre(Locations[level]);
            brightness = 1.f;
        }
    }

    void MissionMap::Advance(float frames, bool animate) noexcept
    {
        const auto& destination = Locations[mission];
        if (!animate)
        {
            pan = duration;
            origin = destination.Origin;
            marker = MarkerCentre(destination);
            brightness = 1.f;
            trace = TraceFrames + 90.f;
            highlight = 120.f;
            sweep = 0.f;
            return;
        }
        sweep = std::fmod(sweep + frames, SweepFrames);
        const float moving = std::min(frames, duration - pan);
        if (moving > 0.f)
        {
            pan += moving;
            const float u = pan / duration;
            if (blackout > 0.f)
            {
                const bool forward = mission == 1;
                const float fall = 1.f - Progress(pan, 0.f, blackout);
                const float rise = Progress(pan, blackout + 1.f, duration);
                if (pan <= blackout)
                {
                    brightness = initialBrightness * (forward ? fall : Eased(Curve::EaseIn, fall));
                }
                else
                {
                    brightness = forward ? Eased(Curve::EaseIn, rise) : rise;
                    origin = destination.Origin;
                }
            }
            else
            {
                origin = from + (destination.Origin - from) * Eased(Curve::EaseInOut, u);
                brightness = std::lerp(initialBrightness, 1.f, u);
            }
            marker = markerFrom + (MarkerCentre(destination) - markerFrom) * (blackout > 0.f ? Eased(Curve::EaseOut, u) : u);
        }
        const float stationary = frames - moving;
        const float beforeHighlight = std::max(0.f, 56.f - trace);
        trace += stationary;
        if (stationary > beforeHighlight)
        {
            highlight = std::fmod(highlight + (stationary - beforeHighlight), ScanFrames);
        }
        if (trace >= 150.f + 360.f)
        {
            // All counter and tick periods divide 360. Keep their clock bounded without replaying the intro.
            trace -= 360.f;
        }
    }

    void MissionMap::Draw(Painter& painter, Point size) const
    {
        const Colour photo = Tinted(Shaded, { brightness, brightness, brightness, 1.f });
        float left = -origin.X;
        for (std::size_t i = 0; i < tiles.size(); i += 2)
        {
            const float side = i == 0 ? 256.f : 384.f;
            if (left < size.X && left + side > 0.f)
            {
                Blit(painter, tiles[i], { left, -origin.Y }, { side, side }, { 0.f, 0.f, 1.f, 1.f }, photo);
                Blit(painter, tiles[i + 1], { left, side - origin.Y }, { side, side }, { 0.f, 0.f, 1.f, 1.f }, photo);
            }
            left += side;
        }
        if (pan < duration || trace < 34.f)
        {
            const float alpha = pan < duration ? 1.f : 1.f - Progress(std::fmod(trace, 13.f), 0.f, 10.f);
            painter.Rectangle({ marker.X - Square * 0.5f, marker.Y - Square * 0.5f, Square, Square }, Faded(Shaded, alpha));
        }
        if (pan >= duration)
        {
            DrawTarget(painter, Locations[mission].Target - origin);
        }
        if (scan && sweep > 0.f)
        {
            const float top = sweep * 10.f - 85.f;
            if (top < size.Y)
            {
                Blit(painter, scan, { 0.f, top }, { size.X, 80.f }, { 0.f, 0.5f, 0.0625f, 0.125f }, ShadedFromARGB(0xA0FFFFFF));
            }
        }
    }

    void MissionMap::DrawTarget(Painter& painter, Point centre) const
    {
        const Point corner = centre - Point{ Side * 0.5f, Side * 0.5f };
        const Point opposite = corner + Point{ Side, Side };
        DrawTicks(painter, corner, trace);
        if (trace < 39.f)
        {
            return;
        }

        // Point draws from the lower left in eight frames, then closes from both ends in ten.
        const float length = std::lerp(Tick, Side, Eased(Curve::EaseOut, Progress(trace, 39.f, 47.f)));
        painter.Rectangle({ corner.X, opposite.Y - length, Stroke, length }, Shaded);
        painter.Rectangle({ corner.X, opposite.Y - Stroke, length, Stroke }, Shaded);
        if (trace < 47.f)
        {
            return;
        }
        const float close = std::lerp(Tick, Side, Eased(Curve::EaseIn, Progress(trace, 47.f, TraceFrames)));
        painter.Rectangle({ corner.X, corner.Y, close, Stroke }, Shaded);
        painter.Rectangle({ opposite.X - Stroke, opposite.Y - close, Stroke, close }, Shaded);
        if (trace < 56.f)
        {
            return;
        }

        const float grid = 0.2f + 0.8f * Eased(Curve::EaseOut, Progress(trace, 56.f, 62.f)) - 0.7f * Progress(trace, 62.f, 69.f);
        for (unsigned i = 1; i < 15; ++i)
        {
            const float step = Side * static_cast<float>(i) / 15.f;
            const Colour ink = Faded(Shaded, grid * (i % 3 == 0 ? 0.7f : 0.4f));
            painter.Rectangle({ corner.X + step, corner.Y, 0.75f, Side }, ink);
            painter.Rectangle({ corner.X, corner.Y + step, Side, 0.75f }, ink);
        }
        if (highlight < 24.f || (highlight >= 69.f && highlight < 89.f))
        {
            // The first pulse wipes across the grid. The second fills it in place.
            const float grow = Eased(Curve::EaseIn, Progress(highlight, 0.f, 7.f));
            const float shrink = Eased(Curve::EaseOut, Progress(highlight, 7.f, 24.f));
            const float span = Side - Stroke;
            const float left = (span - 5.f) * shrink;
            const float width = std::lerp(5.f, span, grow) - left;
            float opacity = grow * (1.f - shrink);
            if (highlight >= 69.f)
            {
                opacity = Progress(highlight, 69.f, 74.f) * (1.f - Eased(Curve::EaseOut, Progress(highlight, 74.f, 89.f)));
            }
            painter.Rectangle({ corner.X + 1.f + (highlight < 24.f ? left : 0.f), corner.Y + 1.f, highlight < 24.f ? width : span, span }, Faded(Shaded, 0.7f * opacity));
        }
        if (codes && trace >= TraceFrames)
        {
            DrawCodes(painter, corner, trace - TraceFrames);
        }
    }

    void MissionMap::DrawCodes(Painter& painter, Point corner, float age) const
    {
        // Common.Numbers_Animated_1 cycles the three short counters independently.
        constexpr std::array Digits = { 9u, 4u, 5u, 0u, 1u, 2u, 3u, 6u, 7u, 8u };
        constexpr std::array Sequences = { "0123456789", "7468593814", "9078125335", "0183954647", "9872165430" };
        constexpr std::array Periods = { 4u, 3u, 3u, 2u, 4u };
        constexpr std::string_view Counters = "012314 3124 12012423120";
        constexpr float Pixel = 1.f / 256.f; ///< Size of a texel on Common's first page.
        Point at = corner + Point{ 107.f, -12.f };
        for (const char digit : Counters)
        {
            if (digit == ' ')
            {
                at.X += 4.f;
                continue;
            }
            const auto track = static_cast<unsigned>(digit - '0');
            const char value = Sequences[track][static_cast<unsigned>(age) / Periods[track] % 10];
            const unsigned cell = Digits[static_cast<unsigned>(value - '0')];
            const float u = (16.f + 4.f * static_cast<float>(cell % 4)) * Pixel;
            const float v = (172.f + 4.f * static_cast<float>(cell / 4)) * Pixel;
            Blit(painter, codes, at, { 4.f, 4.f }, { u, v, 4.f * Pixel, 4.f * Pixel });
            at.X += 2.85f;
        }

        // Text_Static_Animation reveals alternating strips of two widths on successive lines.
        constexpr std::array Lines = { "LL", "SSLL", "SS", "LSLL", "LLS" };
        constexpr std::array Reveal = { 31.f, 40.f, 55.f, 64.f, 79.f };
        for (std::size_t line = 0; line < Lines.size() && age >= Reveal[line]; ++line)
        {
            Point position = corner + Point{ 0.f, 106.f + static_cast<float>(line) * 8.f };
            for (const char segment : std::string_view(Lines[line]))
            {
                const bool small = segment == 'S';
                const float width = small ? 16.f : 32.f;
                const float v = small ? 164.f : 160.f;
                Blit(painter, codes, position, { width, 4.f }, { 0.f, v * Pixel, width * Pixel, 4.f * Pixel });
                position.X += width - 1.f;
            }
        }
    }
}
