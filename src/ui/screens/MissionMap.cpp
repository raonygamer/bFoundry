#include <foundry/ui/screens/MissionMap.hpp>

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
        constexpr float PanFrames = 15.f;    ///< Length of a forward or backward move.
        constexpr float TraceFrames = 57.f;  ///< Frame exposing the finished grid.
        constexpr float ScanFrames = 155.f;  ///< Local target highlight cycle.
        constexpr float SweepFrames = 200.f; ///< Map.ScanAnim cycle.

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
        mission = level;
        from = origin;
        pan = animate ? 0.f : PanFrames;
        trace = 0.f;
        if (!animate)
        {
            origin = Locations[level].Origin;
        }
    }

    void MissionMap::Advance(float frames, bool animate) noexcept
    {
        const auto destination = Locations[mission].Origin;
        if (!animate)
        {
            pan = PanFrames;
            origin = destination;
            trace = TraceFrames + 120.f;
            sweep = 0.f;
            return;
        }
        sweep = std::fmod(sweep + frames, SweepFrames);
        const float moving = std::min(frames, PanFrames - pan);
        pan += moving;
        const float u = pan / PanFrames;
        origin = from + (destination - from) * (u * u * (3.f - 2.f * u));
        trace += frames - moving;
        if (trace >= TraceFrames + ScanFrames)
        {
            trace = TraceFrames + std::fmod(trace - TraceFrames, ScanFrames);
        }
    }

    void MissionMap::Draw(Painter& painter, Point size) const
    {
        float left = -origin.X;
        for (std::size_t i = 0; i < tiles.size(); i += 2)
        {
            const float side = i == 0 ? 256.f : 384.f;
            if (left < size.X && left + side > 0.f)
            {
                Blit(painter, tiles[i], { left, -origin.Y }, { side, side });
                Blit(painter, tiles[i + 1], { left, side - origin.Y }, { side, side });
            }
            left += side;
        }
        if (scan && sweep > 0.f)
        {
            const float top = sweep * 10.f - 85.f;
            if (top < size.Y)
            {
                Blit(painter, scan, { 0.f, top }, { size.X, 80.f }, { 0.f, 0.5f, 0.0625f, 0.125f }, ShadedFromARGB(0xA0FFFFFF));
            }
        }
        if (pan >= PanFrames)
        {
            DrawTarget(painter, Locations[mission].Target - origin);
        }
    }

    void MissionMap::DrawTarget(Painter& painter, Point centre) const
    {
        constexpr float Side = 100.f; ///< Edge of the target in map units.
        const Point corner = centre - Point{ Side * 0.5f, Side * 0.5f };
        const Point opposite = corner + Point{ Side, Side };
        const float length = Side * std::clamp((trace - 6.f) / 33.f, 0.f, 1.f);
        const float close = Side * std::clamp((trace - 39.f) / (TraceFrames - 39.f), 0.f, 1.f);
        painter.Rectangle({ corner.X, opposite.Y - length, 2.f, length }, Shaded);
        painter.Rectangle({ corner.X, opposite.Y - 2.f, length, 2.f }, Shaded);
        painter.Rectangle({ corner.X, corner.Y, close, 2.f }, Shaded);
        painter.Rectangle({ opposite.X - 2.f, opposite.Y - close, 2.f, close }, Shaded);
        if (trace < TraceFrames)
        {
            return;
        }

        const Colour grid = ShadedFromARGB(0x58FFFFFF);
        for (unsigned i = 1; i < 15; ++i)
        {
            const float step = Side * static_cast<float>(i) / 15.f;
            painter.Rectangle({ corner.X + step, corner.Y, 0.5f, Side }, grid);
            painter.Rectangle({ corner.X, corner.Y + step, Side, 0.5f }, grid);
        }
        const float age = trace - TraceFrames;
        if (age < 20.f)
        {
            const float u = age / 20.f;
            painter.Rectangle({ corner.X, corner.Y, Side * std::min(1.f, 2.f * u), Side }, { 0.5f, 0.5f, 0.5f, 1.f - std::abs(2.f * u - 1.f) });
        }
        if (codes)
        {
            DrawCodes(painter, corner, age);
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
