#include <foundry/ui/hud/PanelArtwork.hpp>

#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace foundry::ui::hud
{
    using namespace scene;

    namespace
    {
        constexpr float EdgeWidth = 1.f; ///< Thickness of the light on the plates.
        /// How far the middle of that light moves along the edge where the edge turns by 45 degrees.
        constexpr float EdgeTurn = 0.207f;

        /// Shares a figure made of outlines.
        ///
        /// @param outlines Outlines and holes.
        /// @param feather Extent of the fade inside the edges.
        /// @return The figure.
        std::shared_ptr<const Path> Figure(std::vector<Contour> outlines, float feather = 0.f)
        {
            return std::make_shared<const Path>(std::move(outlines), feather);
        }

        /// Joins strokes, which must not touch, into one figure.
        ///
        /// @param lines Points of each stroke.
        /// @param width Thickness of all.
        /// @return The figure.
        std::shared_ptr<const Path> Lines(const std::vector<std::vector<Point>>& lines, float width)
        {
            std::vector<Contour> outlines;
            for (const auto& line : lines)
            {
                for (Contour& side : Stroke(line, width))
                    outlines.push_back(std::move(side));
            }
            return Figure(std::move(outlines));
        }

        /// Outlines a hand grenade: a disc under a neck, with the ring of the pin at the neck's corner.
        ///
        /// @return The outline around all of it and the hole of the ring.
        std::vector<Contour> GrenadeOutlines()
        {
            constexpr Point Body = { 4.5f, 9.2f }, Ring = { 7.f, 1.95f };
            constexpr float BodyRadius = 4.45f, RingRadius = 1.9f, Wire = 0.7f;
            constexpr float Neck = 1.9f, Top = 2.9f, Bottom = 3.9f; // Half the neck's width and its straight part.
            constexpr float Shoulder = 3.1f;                        // Where the neck's curve meets the disc.
            constexpr int Steps = 32;
            Contour outline;
            // Angles run clockwise from straight up.
            const auto arc = [&](Point middle, float radius, float from, float to)
            {
                for (int i = 0; i <= Steps; ++i)
                {
                    const float angle = std::lerp(from, to, static_cast<float>(i) / static_cast<float>(Steps));
                    outline.push_back({ middle.X + radius * std::sin(angle), middle.Y - radius * std::cos(angle) });
                }
            };
            constexpr float Turn = 2.f * std::numbers::pi_v<float>;
            const float opening = std::asin(Shoulder / BodyRadius);
            const Point shoulder = { Shoulder, -BodyRadius * std::cos(opening) };
            // The curve leaves the neck straight down and reaches the disc along its edge.
            const Point bend = { Neck, shoulder.Y - (Shoulder - Neck) * std::tan(opening) };
            const auto flare = [&](float side, bool down)
            {
                for (int i = 0; i <= Steps; ++i)
                {
                    const float step = static_cast<float>(i) / static_cast<float>(Steps), t = down ? step : 1.f - step;
                    const Point at = Point{ Neck, Bottom - Body.Y } * ((1.f - t) * (1.f - t)) + bend * (2.f * t * (1.f - t)) + shoulder * (t * t);
                    outline.push_back({ Body.X + side * at.X, Body.Y + at.Y });
                }
            };
            outline.push_back({ Body.X - Neck, Top });
            // Round the ring from where it leaves the neck's top to where it meets its side.
            arc(Ring, RingRadius, -std::acos((Ring.Y - Top) / RingRadius), Turn / 2.f - std::asin((Body.X + Neck - Ring.X) / RingRadius));
            flare(1.f, true);
            arc(Body, BodyRadius, opening, Turn - opening);
            flare(-1.f, false);
            return { std::move(outline), Ellipse(Ring, { RingRadius - Wire, RingRadius - Wire }) };
        }
    }

    PanelArtwork::PanelArtwork() :
        TopPlate(Figure({ { { 0.f, 3.f }, { 9.f, 3.f }, { 9.f, 1.f }, { 14.f, 1.f }, { 14.f, 3.f }, { 49.4f, 3.f }, { 52.4f, 6.f }, { 87.f, 6.f }, { 90.f, 3.f }, { 126.f, 3.f }, { 129.f, 0.f }, { 134.f, 0.f }, { 134.f, 11.f }, { 116.f, 29.f }, { 0.f, 29.f } } })),
        TopEdge(Lines({ { { 0.f, 3.5f }, { 9.f, 3.5f } }, { { 9.f, 1.5f }, { 14.f, 1.5f } }, { { 14.f, 3.5f }, { 49.4f - EdgeTurn, 3.5f }, { 52.4f - EdgeTurn, 6.5f }, { 87.f + EdgeTurn, 6.5f }, { 90.f + EdgeTurn, 3.5f }, { 126.f + EdgeTurn, 3.5f }, { 129.f + EdgeTurn, 0.5f }, { 134.f, 0.5f } } }, EdgeWidth)),
        BottomPlate(Figure({ { { 0.f, 0.f }, { 93.f, 0.f }, { 71.f, 22.f }, { 20.f, 22.f }, { 20.f, 25.f }, { 17.f, 25.f }, { 17.f, 24.f }, { 12.f, 24.f }, { 12.f, 22.f }, { 0.f, 22.f } } })),
        BottomEdge(Lines({ { { 0.f, 1.5f }, { 89.f, 1.5f } } }, EdgeWidth)),
        Rising(Lines({ { { 11.5f, 1.f }, { 1.5f, 11.5f } } }, 1.4f)),
        Falling(Lines({ { { 0.5f, 1.f }, { 10.5f, 11.5f } } }, 1.4f)),
        Medkit(Figure({ { { 4.f, 0.f }, { 8.f, 0.f }, { 8.f, 4.f }, { 12.f, 4.f }, { 12.f, 8.f }, { 8.f, 8.f }, { 8.f, 12.f }, { 4.f, 12.f }, { 4.f, 8.f }, { 0.f, 8.f }, { 0.f, 4.f }, { 4.f, 4.f } } })),
        Grenade(Figure(GrenadeOutlines())),
        Glow(Figure({ Ellipse({ 8.f, 8.f }, { 8.f, 8.f }) }, 7.f))
    {
    }

    const PanelArtwork& PanelArtwork::Get()
    {
        static const PanelArtwork Shared;
        return Shared;
    }
}
