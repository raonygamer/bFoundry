#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>

#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Fill.hpp>

#include <memory>
#include <string_view>

namespace foundry::ui::scene
{
    NodeID RulerBlueprint::construct(NodeTree& tree, NodeID parent) const
    {
        const bool right = Standing == Side::Right;
        const float outward = right ? 1.f : -1.f;
        const NodeID ruler = tree.create(parent, "ruler");
        Layout& point = tree.editLayout(ruler);
        point.Width = Length::fixed(0.f);
        point.Height = Length::fixed(0.f);
        // A part of size, its inner edge gap out from the point, centred on it down.
        const auto part = [&](std::string_view name, Point size, float gap)
        {
            const NodeID made = tree.create(ruler, name);
            Layout& layout = tree.editLayout(made);
            layout.Width = Length::fixed(size.X);
            layout.Height = Length::fixed(size.Y);
            layout.Align = { right ? 0.f : 1.f, 0.5f };
            tree.editTransform(made).Translation.X = outward * gap;
            return made;
        };
        tree.add<Fill>(part("curtain", { CurtainReach, 2.f * CurtainReach }, CurtainGap), Fill{ .Tint = Curtain });
        tree.add<Fill>(part("bar", { BarWidth, BarHeight }, 0.f), Fill{ .Tint = Tint });
        // One spacing more than they show, which they scroll through.
        const NodeID ticks = part("ticks", { Ticks.Long, TicksHeight + Ticks.Spacing }, TicksGap);
        RulerTicks drawn = Ticks;
        drawn.Tint = Tint;
        drawn.Leftward = !right;
        tree.add<RulerTicks>(ticks, drawn);
        if (ScrollSeconds > 0.f)
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = ScrollSeconds;
            clip->Tracks.push_back({ .Property = AnimatedProperty::TranslationY, .Keys = { { 0.f, 0.f }, { ScrollSeconds, -outward * Ticks.Spacing } } });
            tree.add<Animation>(ticks, Animation{ .Clip = std::move(clip), .AtEnd = Animation::Ending::Loop });
        }
        return ruler;
    }
}
