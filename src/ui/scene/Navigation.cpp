#include <foundry/ui/scene/Navigation.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Scene.hpp>
#include <foundry/ui/scene/SceneInput.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>

#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <utility>

namespace foundry::ui::scene
{
    namespace
    {
        // How much a step across the way the focus moves counts against a node, by a step
        // along it.
        constexpr float SidewaysWeight = 2.f;
        // How far along the way a node's centre must be from the focused one's to be that
        // way, in canvas units.
        constexpr float LeastAlong = 0.01f;

        const Selectable* selectable(const NodeTree& tree, NodeID node) noexcept
        {
            return node && tree.alive(node) ? tree.get<Selectable>(node) : nullptr;
        }

        // Whether the focus can be on node.
        bool takes(const NodeTree& tree, NodeID node) noexcept
        {
            const Selectable* found = selectable(tree, node);
            return found && found->Enabled && tree.shown(node);
        }

        // Each node in tree order, the order it is drawn in, until visit returns true: the
        // one it stopped on.
        template <typename Visit>
        NodeID inTreeOrder(const NodeTree& tree, Visit&& visit)
        {
            NodeID node = tree.root();
            while (node)
            {
                if (visit(node))
                {
                    return node;
                }
                NodeID next = tree.firstChild(node);
                while (!next && node)
                {
                    next = tree.nextSibling(node);
                    if (!next)
                    {
                        node = tree.parent(node);
                    }
                }
                node = next;
            }
            return {};
        }

        Point centre(const NodeTree& tree, NodeID node) noexcept
        {
            return tree.world(node).apply(tree.slot(node).size().scaled({ 0.5f, 0.5f }));
        }

        // Whether point, in canvas units, falls in node's slot as it was last drawn, within
        // its own clip and those above it, as they cut what it draws.
        bool hits(const NodeTree& tree, NodeID node, Point point) noexcept
        {
            Affine inverse;
            if (!tree.world(node).invert(inverse))
            {
                return false;
            }
            const Point local = inverse.apply(point);
            const Point size = tree.slot(node).size();
            if (local.X < 0.f || local.Y < 0.f || local.X > size.X || local.Y > size.Y)
            {
                return false;
            }
            for (NodeID clipped = node; clipped; clipped = tree.parent(clipped))
            {
                const std::optional<Rect>& clip = tree.transform(clipped).Clip;
                if (!clip)
                {
                    continue;
                }
                Affine into;
                if (!tree.world(clipped).invert(into))
                {
                    return false;
                }
                const Point at = into.apply(point);
                if (at.X < clip->X || at.Y < clip->Y || at.X > clip->X + clip->Width || at.Y > clip->Y + clip->Height)
                {
                    return false;
                }
            }
            return true;
        }

        // The first node in tree order the focus can be on.
        NodeID first(const NodeTree& tree)
        {
            return inTreeOrder(tree, [&](NodeID node)
            {
                return takes(tree, node);
            });
        }

        // The top-most node the focus can be on under point: the last drawn.
        NodeID under(const NodeTree& tree, Point point)
        {
            NodeID top;
            inTreeOrder(tree, [&](NodeID node)
            {
                if (takes(tree, node) && hits(tree, node, point))
                {
                    top = node;
                }
                return false;
            });
            return top;
        }

        // The node the focus moves to from from, the way of direction: the one from names
        // that way, or the nearest whose centre lies that way.
        NodeID neighbour(const NodeTree& tree, NodeID from, NodeID named, Point direction)
        {
            if (named)
            {
                return takes(tree, named) ? named : NodeID{};
            }
            const ComponentArray<Selectable>* all = tree.components<Selectable>();
            if (!all)
            {
                return {};
            }
            const Point origin = centre(tree, from);
            NodeID best;
            float bestScore = std::numeric_limits<float>::infinity();
            for (std::size_t index = 0; index < all->size(); index++)
            {
                const NodeID node = tree.nodeAt(all->ownerAt(static_cast<std::uint32_t>(index)));
                if (node == from || !takes(tree, node))
                {
                    continue;
                }
                const Point centred = centre(tree, node);
                const Point offset = { centred.X - origin.X, centred.Y - origin.Y };
                const float along = offset.X * direction.X + offset.Y * direction.Y;
                if (along < LeastAlong)
                {
                    continue;
                }
                const float sideways = std::abs(offset.X * direction.Y - offset.Y * direction.X);
                const float score = along + SidewaysWeight * sideways;
                if (score < bestScore)
                {
                    bestScore = score;
                    best = node;
                }
            }
            return best;
        }

        void select(Scene& scene, NodeID node)
        {
            const Selectable* found = selectable(scene.nodes(), node);
            if (found && found->OnSelect)
            {
                // A copy: the function may destroy its node.
                const std::function<void()> run = found->OnSelect;
                run();
            }
        }

        struct Way
        {
            MenuAction Action;
            Point Direction;
            NodeID Selectable::* Named;
        };

        constexpr std::array<Way, 4> Ways = { {
            { MenuAction::Up, { 0.f, -1.f }, &Selectable::Up },
            { MenuAction::Down, { 0.f, 1.f }, &Selectable::Down },
            { MenuAction::Left, { -1.f, 0.f }, &Selectable::Left },
            { MenuAction::Right, { 1.f, 0.f }, &Selectable::Right },
        } };
    }

    void navigate(Scene& scene, SceneInput& input)
    {
        if (input.pressed(MenuAction::Back) && scene.back())
        {
            input.consume(MenuAction::Back);
        }
        const NodeTree& tree = scene.nodes();
        const ComponentArray<Selectable>* all = tree.components<Selectable>();
        if (!all || all->size() == 0)
        {
            if (scene.focused())
            {
                scene.focus({});
            }
            return;
        }
        // Wherever nothing has it, or the node it was on went: the first that takes it.
        if (!takes(tree, scene.focused()))
        {
            scene.focus(first(tree));
        }

        if (const std::optional<Point> pointer = input.pointer(); pointer && (input.pointerMoved() || input.clicked()))
        {
            const NodeID hit = under(tree, *pointer);
            if (hit)
            {
                const bool clicked = input.clicked();
                input.consumePointer();
                scene.focus(hit);
                if (clicked && scene.focused() == hit)
                {
                    select(scene, hit);
                    return;
                }
            }
        }

        if (!scene.focused())
        {
            return;
        }
        for (const Way& way : Ways)
        {
            if (!input.pressed(way.Action))
            {
                continue;
            }
            input.consume(way.Action);
            const NodeID from = scene.focused();
            const Selectable* focused = selectable(tree, from);
            if (!focused)
            {
                return;
            }
            if (const NodeID to = neighbour(tree, from, focused->*way.Named, way.Direction))
            {
                scene.focus(to);
            }
        }
        if (input.pressed(MenuAction::Confirm) && scene.focused())
        {
            input.consume(MenuAction::Confirm);
            select(scene, scene.focused());
        }
    }
}
