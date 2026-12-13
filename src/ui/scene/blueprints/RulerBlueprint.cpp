#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>

#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>

#include <array>
#include <memory>
#include <span>
#include <string_view>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr float FrameSeconds = 1.f / 30.f; ///< Duration of a tick animation frame in seconds.

        /// Coloured shape with opacity and bounds relative to the ruler's original side.
        struct Piece
        {
            std::string_view Name; ///< Child name used for lookups.
            Rect Box;              ///< Authored bounds relative to the ruler origin.
            float Opacity = 1.f;   ///< Multiplier on the ruler tint's alpha.
        };

        /// Movie geometry and tick keys for one ruler. The slot begins on a long tick and a complete loop scrolls
        /// one spacing.
        struct Design
        {
            RulerBlueprint::Side Standing; ///< Side for which the geometry was authored.
            Rect Curtain;                  ///< Background bounds extending away from the page.
            Rect Rail;                     ///< Bar used to align page content.
            std::span<const Piece> Pieces; ///< Static shapes in drawing order.
            Rect Ticks;                    ///< Slot with the first long tick at its top.
            std::span<const float> Scroll; ///< Vertical offsets by frame for one repeating interval.
        };

        /// Right rail geometry.
        ///
        /// @note Common's ruler_ line 2 (53) has strips at depths 3 and 5, bar at 9 and ticks at 7, moved up by
        ///       sprite 51 from 12.5 + 10.
        constexpr Rect LineBar = { 10.05f, -235.5f, 5.f, 491.f };
        /// Side strips and bar for the right rail.
        constexpr std::array LinePieces = { Piece{ "strip", { 5.f, -265.498f, 2.f, 552.996f } }, Piece{ "strip", { 0.f, -265.498f, 2.f, 552.996f } }, Piece{ "bar", LineBar } };
        /// Upward offsets over ten frames in movie units.
        constexpr std::array<float, 10> LineScroll = { 0.f, -2.1f, -4.2f, -6.35f, -8.45f, -10.55f, -12.65f, -14.8f, -16.9f, -19.f };
        /// Complete right-side design including its curtain and tick region.
        constexpr Design Line = { RulerBlueprint::Side::Right, { 14.005f, -300.f, 999.99f, 600.f }, LineBar, LinePieces, { 13.15f, -277.5f, 9.7f, 570.f }, LineScroll };

        /// Left rail geometry.
        ///
        /// @note Common's Rolling number& bar (58) has squares at depths 3 and 5, sprite 56's bar and strip, and
        ///       mirrored ticks at depth 10 moved down by sprite 57 from 4 + 10.
        constexpr Rect RollingBarBar = { -57.225f, -248.85f, 6.95f, 491.f };
        /// Squares, bar and translucent strip on the left.
        constexpr std::array RollingBarPieces = { Piece{ "square", { -58.f, -189.f, 4.f, 4.f } }, Piece{ "square", { -58.f, -195.f, 4.f, 4.f } }, Piece{ "bar", RollingBarBar }, Piece{ "strip", { -47.2f, -288.348f, 2.f, 552.996f }, 0.6f } };
        /// Downward offsets over twenty frames in movie units.
        constexpr std::array<float, 20> RollingBarScroll = { 0.f, 1.f, 2.f, 3.f, 4.f, 5.05f, 6.05f, 7.05f, 8.05f, 9.05f, 10.05f, 11.05f, 12.05f, 13.05f, 14.05f, 15.1f, 16.1f, 17.1f, 18.1f, 19.1f };
        /// Complete left-side design with the two squares.
        constexpr Design RollingBar = { RulerBlueprint::Side::Left, { -1056.995f, -300.f, 999.99f, 600.f }, RollingBarBar, RollingBarPieces, { -65.f, -286.f, 9.7f, 570.f }, RollingBarScroll };

        /// Confirmation ruler's bar and strip.
        ///
        /// @note Core's Ruler_Line1 (39) uses sprite 38's bar and strip and sprite 37's ticks with the rolling
        ///       bar's timing and no squares.
        constexpr std::array PlainBarPieces = { Piece{ "bar", RollingBarBar }, Piece{ "strip", { -47.2f, -288.348f, 2.f, 552.996f }, 0.6f } };
        /// Left-side variant sharing the rolling ruler's curtain and scroll.
        constexpr Design PlainBar = { RulerBlueprint::Side::Left, RollingBar.Curtain, RollingBarBar, PlainBarPieces, RollingBar.Ticks, RollingBarScroll };

        /// Resolves a ruler variant to immutable artwork.
        ///
        /// @param type Requested variant.
        /// @return Static design, defaulting to Line.
        const Design& GetDesign(RulerType type) noexcept
        {
            if (type == RulerType::RollingBar)
            {
                return RollingBar;
            }
            if (type == RulerType::PlainBar)
            {
                return PlainBar;
            }
            return Line;
        }

        /// Mirrors artwork for the opposite side.
        ///
        /// @param box Authored rectangle.
        /// @param mirrored Whether the chosen side differs from the original.
        /// @return Box reflected horizontally about the origin if requested, otherwise unchanged.
        Rect Across(Rect box, bool mirrored) noexcept
        {
            if (mirrored)
            {
                box.X = -box.X - box.Width;
            }
            return box;
        }

        /// Adds a fixed-size part relative to a ruler's origin.
        ///
        /// @param tree Tree receiving the part.
        /// @param ruler Origin node.
        /// @param name Child name.
        /// @param box Part bounds in ruler coordinates.
        /// @return New child handle.
        NodeID Place(NodeTree& tree, NodeID ruler, std::string_view name, const Rect& box)
        {
            const NodeID made = tree.Create(ruler, name);
            Layout& layout = tree.EditLayout(made);
            layout.Width = Length::Fixed(box.Width);
            layout.Height = Length::Fixed(box.Height);
            tree.EditTransform(made).Translation = box.GetOrigin();
            return made;
        }
    }

    float RulerBlueprint::GetCurtainEdge() const noexcept
    {
        const Design& drawn = GetDesign(Type);
        const bool mirrored = Standing.value_or(drawn.Standing) != drawn.Standing;
        const Rect curtain = Across(drawn.Curtain, mirrored);
        return Standing.value_or(drawn.Standing) == Side::Right ? curtain.X : curtain.X + curtain.Width;
    }

    float RulerBlueprint::GetRailBack() const noexcept
    {
        const Rect bar = GetRail();
        return Standing.value_or(GetDesign(Type).Standing) == Side::Right ? bar.X + bar.Width : bar.X;
    }

    float RulerBlueprint::GetContentEdge() const noexcept
    {
        const bool right = Standing.value_or(GetDesign(Type).Standing) == Side::Right;
        return GetRailBack() + (right ? ContentInset : -ContentInset);
    }

    Rect RulerBlueprint::GetRail() const noexcept
    {
        const Design& drawn = GetDesign(Type);
        return Across(drawn.Rail, Standing.value_or(drawn.Standing) != drawn.Standing);
    }

    float RulerBlueprint::GetRailEdge() const noexcept
    {
        const Rect bar = GetRail();
        return Standing.value_or(GetDesign(Type).Standing) == Side::Right ? bar.X : bar.X + bar.Width;
    }

    NodeID RulerBlueprint::Construct(NodeTree& tree, NodeID parent) const
    {
        const Design& drawn = GetDesign(Type);
        const bool mirrored = Standing.value_or(drawn.Standing) != drawn.Standing;
        const NodeID ruler = tree.Create(parent, "ruler");
        Layout& point = tree.EditLayout(ruler);
        point.Width = Length::Fixed(0.f);
        point.Height = Length::Fixed(0.f);

        tree.Add<Fill>(Place(tree, ruler, "curtain", Across(drawn.Curtain, mirrored)), Fill{ .Tint = Curtain });
        for (const Piece& piece : drawn.Pieces)
        {
            tree.Add<Fill>(Place(tree, ruler, piece.Name, Across(piece.Box, mirrored)), Fill{ .Tint = Faded(Tint, piece.Opacity) });
        }
        const Rect ticksBox = Across(drawn.Ticks, mirrored);
        const NodeID ticks = Place(tree, ruler, "ticks", ticksBox);
        const bool leftward = (drawn.Standing == Side::Left) != mirrored;
        tree.Add<RulerTicks>(ticks, RulerTicks{ .Tint = Tint, .Leftward = leftward });
        if (Scrolls && !drawn.Scroll.empty())
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(drawn.Scroll.size()) * FrameSeconds;
            AnimationTrack scroll = { .Property = AnimatedProperty::TranslationY };
            for (std::size_t frame = 0; frame < drawn.Scroll.size(); frame++)
            {
                scroll.Keys.push_back({ static_cast<float>(frame) * FrameSeconds, ticksBox.Y + drawn.Scroll[frame] });
            }
            // A spacing on, where the loop starts again, drawn as it started: smooth between
            // the frames, the last's included.
            const float spacing = drawn.Scroll.back() < 0.f ? -RulerTicks{}.Spacing : RulerTicks{}.Spacing;
            scroll.Keys.push_back({ clip->Length, ticksBox.Y + spacing });
            clip->Tracks.push_back(std::move(scroll));
            tree.Add<Animation>(ticks, Animation{ .Clip = std::move(clip), .AtEnd = Animation::Ending::Loop });
        }
        return ruler;
    }
}
