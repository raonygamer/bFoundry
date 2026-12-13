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
        constexpr float FrameSeconds = 1.f / 30.f;

        // A piece of a ruler, in its movie's units from its origin, on the side it stands
        // on: in its colour, at an opacity.
        struct Piece
        {
            std::string_view Name;
            Rect Box;
            float Opacity = 1.f;
        };

        // A ruler as its movie has it: its curtain, its pieces, among them its rail, and its
        // ticks, whose slot starts a long tick and whose scroll is keyed by frame, looped: a
        // tick spacing over the loop.
        struct Design
        {
            RulerBlueprint::Side Standing;
            Rect Curtain;
            Rect Rail;
            std::span<const Piece> Pieces;
            Rect Ticks;
            std::span<const float> Scroll;
        };

        // ruler_ line 2 (common's 53): strips d3 and d5, the bar d9, and the ticks d7, which
        // its sprite 51 moves up, from 12.5 + 10 down by frame.
        constexpr Rect LineBar = { 10.05f, -235.5f, 5.f, 491.f };
        constexpr std::array LinePieces = { Piece{ "strip", { 5.f, -265.498f, 2.f, 552.996f } }, Piece{ "strip", { 0.f, -265.498f, 2.f, 552.996f } }, Piece{ "bar", LineBar } };
        constexpr std::array<float, 10> LineScroll = { 0.f, -2.1f, -4.2f, -6.35f, -8.45f, -10.55f, -12.65f, -14.8f, -16.9f, -19.f };
        constexpr Design Line = { RulerBlueprint::Side::Right, { 14.005f, -300.f, 999.99f, 600.f }, LineBar, LinePieces, { 13.15f, -277.5f, 9.7f, 570.f }, LineScroll };

        // Rolling number& bar (common's 58): the squares d3 and d5, its sprite 56's bar and
        // strip, and the ticks d10, mirrored, which its sprite 57 moves down, from 4 + 10.
        constexpr Rect RollingBarBar = { -57.225f, -248.85f, 6.95f, 491.f };
        constexpr std::array RollingBarPieces = { Piece{ "square", { -58.f, -189.f, 4.f, 4.f } }, Piece{ "square", { -58.f, -195.f, 4.f, 4.f } }, Piece{ "bar", RollingBarBar }, Piece{ "strip", { -47.2f, -288.348f, 2.f, 552.996f }, 0.6f } };
        constexpr std::array<float, 20> RollingBarScroll = { 0.f, 1.f, 2.f, 3.f, 4.f, 5.05f, 6.05f, 7.05f, 8.05f, 9.05f, 10.05f, 11.05f, 12.05f, 13.05f, 14.05f, 15.1f, 16.1f, 17.1f, 18.1f, 19.1f };
        constexpr Design RollingBar = { RulerBlueprint::Side::Left, { -1056.995f, -300.f, 999.99f, 600.f }, RollingBarBar, RollingBarPieces, { -65.f, -286.f, 9.7f, 570.f }, RollingBarScroll };

        // Ruler_Line1 (core's 39): its sprite 38's bar and strip, as the Rolling number& bar's,
        // and its sprite 37's ticks, which scroll as the Rolling number& bar's; no squares.
        constexpr std::array PlainBarPieces = { Piece{ "bar", RollingBarBar }, Piece{ "strip", { -47.2f, -288.348f, 2.f, 552.996f }, 0.6f } };
        constexpr Design PlainBar = { RulerBlueprint::Side::Left, RollingBar.Curtain, RollingBarBar, PlainBarPieces, RollingBar.Ticks, RollingBarScroll };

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

        // box on the other side of the origin where mirrored.
        Rect Across(Rect box, bool mirrored) noexcept
        {
            if (mirrored)
            {
                box.X = -box.X - box.Width;
            }
            return box;
        }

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
