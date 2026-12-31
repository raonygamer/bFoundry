#include <foundry/ui/hud/PanelParts.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Shape.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <utility>

namespace foundry::ui::hud
{
    using namespace scene;

    NodeID AddPlate(NodeTree& tree, NodeID parent, std::string_view name, Point size, std::shared_ptr<const scene::Path> plate, std::shared_ptr<const scene::Path> edge, const PlateStyle& style)
    {
        const NodeID node = screens::Box(tree, parent, name, size);
        const auto draw = [&](std::string_view part, std::shared_ptr<const Path> figure, Colour tint)
        {
            const NodeID drawn = tree.Create(node, part);
            tree.Add<Shape>(drawn, Shape{ .Figure = std::move(figure), .Tint = tint });
            if (style.Mirrored)
                tree.EditTransform(drawn).Scale.X = -1.f;
        };
        draw("plate", std::move(plate), style.Fill);
        draw("edge", std::move(edge), style.Edge);
        return node;
    }

    NodeID AddFitted(NodeTree& tree, NodeID parent, std::string_view name, Point align, Edges margin)
    {
        const NodeID node = tree.Create(parent, name);
        Layout& layout = tree.EditLayout(node);
        layout.Width = layout.Height = Length::Fit();
        layout.Align = align;
        layout.Margin = margin;
        return node;
    }

    void PlayMovement(NodeTree& tree, NodeID node, std::shared_ptr<const scene::AnimationClip> clip)
    {
        Animation& animation = *tree.Edit<Animation>(node);
        animation.Clip = std::move(clip);
        animation.Play();
    }

    std::shared_ptr<const scene::AnimationClip> Movement(std::vector<scene::AnimationTrack> tracks)
    {
        return std::make_shared<const AnimationClip>(AnimationClip{ .Tracks = std::move(tracks) });
    }
}
