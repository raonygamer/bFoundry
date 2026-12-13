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
        /// How much a step across the way the focus moves counts against a node, by a step along it.
        constexpr float SidewaysWeight = 2.f;
        /// How far along the way a node's centre must be from the focused one's to be that way, in canvas units.
        constexpr float LeastAlong = 0.01f;

        /// Looks up focus behavior without using stale handles.
        ///
        /// @param tree Current layout and component state.
        /// @param node Node to test.
        /// @return Borrowed component or null for a missing component, empty handle or dead node.
        const Selectable* FindSelectable(const NodeTree& tree, NodeID node) noexcept
        {
            return node && tree.IsAlive(node) ? tree.GetComponent<Selectable>(node) : nullptr;
        }

        /// Checks focus eligibility.
        ///
        /// @param tree Current layout and component state.
        /// @param node Node to test.
        /// @return True for a live, shown and enabled selectable.
        bool Takes(const NodeTree& tree, NodeID node) noexcept
        {
            const Selectable* found = FindSelectable(tree, node);
            return found && found->Enabled && tree.IsShown(node);
        }

        /// Visits parents before children in sibling order until the predicate succeeds.
        ///
        /// @tparam Visit Predicate callable with a node handle.
        /// @param tree Current layout and component state.
        /// @param visit Returns true to end the walk.
        /// @return First accepted node, empty if none matched.
        template <typename Visit>
        NodeID InTreeOrder(const NodeTree& tree, Visit&& visit)
        {
            NodeID node = tree.GetRoot();
            while (node)
            {
                if (visit(node))
                {
                    return node;
                }
                NodeID next = tree.FirstChild(node);
                while (!next && node)
                {
                    next = tree.NextSibling(node);
                    if (!next)
                    {
                        node = tree.Parent(node);
                    }
                }
                node = next;
            }
            return {};
        }

        /// Maps a slot's midpoint through its current transform.
        ///
        /// @param tree Current layout and component state.
        /// @param node Node to test.
        /// @return Centre in canvas units.
        Point Centre(const NodeTree& tree, NodeID node) noexcept
        {
            return tree.World(node).Apply(tree.Slot(node).GetSize().Scaled({ 0.5f, 0.5f }));
        }

        /// Tests the transformed slot and its own and ancestor clips.
        ///
        /// @param tree Current layout and component state.
        /// @param node Node to test.
        /// @param point Pointer position in canvas units.
        /// @return False outside any bound or if a required transform cannot be inverted.
        bool Hits(const NodeTree& tree, NodeID node, Point point) noexcept
        {
            Affine inverse;
            if (!tree.World(node).Invert(inverse))
            {
                return false;
            }
            const Point local = inverse.Apply(point);
            const Point size = tree.Slot(node).GetSize();
            if (local.X < 0.f || local.Y < 0.f || local.X > size.X || local.Y > size.Y)
            {
                return false;
            }
            for (NodeID clipped = node; clipped; clipped = tree.Parent(clipped))
            {
                const std::optional<Rect>& clip = tree.GetTransform(clipped).Clip;
                if (!clip)
                {
                    continue;
                }
                Affine into;
                if (!tree.World(clipped).Invert(into))
                {
                    return false;
                }
                const Point at = into.Apply(point);
                if (at.X < clip->X || at.Y < clip->Y || at.X > clip->X + clip->Width || at.Y > clip->Y + clip->Height)
                {
                    return false;
                }
            }
            return true;
        }

        /// Chooses an initial focus in tree order.
        ///
        /// @param tree Current layout and component state.
        /// @return First eligible node, empty if none is available.
        NodeID First(const NodeTree& tree)
        {
            return InTreeOrder(tree, [&](NodeID node)
            {
                return Takes(tree, node);
            });
        }

        /// Picks the last eligible hit in tree order.
        ///
        /// @param tree Current layout and component state.
        /// @param point Pointer position in canvas units.
        /// @return Matching node or an empty handle.
        NodeID Under(const NodeTree& tree, Point point)
        {
            NodeID top;
            InTreeOrder(tree, [&](NodeID node)
            {
                if (Takes(tree, node) && Hits(tree, node, point))
                {
                    top = node;
                }
                return false;
            });
            return top;
        }

        /// Follows an explicit directional link or ranks candidates ahead by distance with a sideways penalty.
        ///
        /// @param tree Current layout and component state.
        /// @param from Currently focused node.
        /// @param named Explicit target, empty to search by position.
        /// @param direction Unit direction of travel.
        /// @return Eligible target or an empty handle, including when a specified link cannot receive focus.
        NodeID Neighbour(const NodeTree& tree, NodeID from, NodeID named, Point direction)
        {
            if (named)
            {
                return Takes(tree, named) ? named : NodeID{};
            }
            const ComponentArray<Selectable>* all = tree.GetComponents<Selectable>();
            if (!all)
            {
                return {};
            }
            const Point origin = Centre(tree, from);
            NodeID best;
            float bestScore = std::numeric_limits<float>::infinity();
            for (std::size_t index = 0; index < all->GetSize(); index++)
            {
                const NodeID node = tree.NodeAt(all->OwnerAt(static_cast<std::uint32_t>(index)));
                if (node == from || !Takes(tree, node))
                {
                    continue;
                }
                const Point centred = Centre(tree, node);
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

        /// Copies and calls an available selection callback so it can safely destroy its node.
        ///
        /// @param scene Owner of the selection.
        /// @param node Node to activate.
        void Select(Scene& scene, NodeID node)
        {
            const Selectable* found = FindSelectable(scene.GetNodes(), node);
            if (found && found->OnSelect)
            {
                // A copy: the function may destroy its node.
                const std::function<void()> run = found->OnSelect;
                run();
            }
        }

        /// Associates a directional command with its search vector and explicit link.
        struct Way
        {
            MenuAction Action;          ///< Press or repeat that requests the move.
            Point Direction;            ///< Unit direction in canvas coordinates.
            NodeID Selectable::* Named; ///< Member supplying an optional destination on the focused component.
        };

        /// Directional commands in processing order for simultaneous input.
        constexpr std::array<Way, 4> Ways = { {
            { MenuAction::Up, { 0.f, -1.f }, &Selectable::Up },
            { MenuAction::Down, { 0.f, 1.f }, &Selectable::Down },
            { MenuAction::Left, { -1.f, 0.f }, &Selectable::Left },
            { MenuAction::Right, { 1.f, 0.f }, &Selectable::Right },
        } };
    }

    void Navigate(Scene& scene, SceneInput& input)
    {
        if (input.Pressed(MenuAction::Back) && scene.Back())
        {
            input.Consume(MenuAction::Back);
        }
        const NodeTree& tree = scene.GetNodes();
        const ComponentArray<Selectable>* all = tree.GetComponents<Selectable>();
        if (!all || all->GetSize() == 0)
        {
            if (scene.GetFocused())
            {
                scene.Focus({});
            }
            return;
        }
        // Wherever nothing has it, or the node it was on went: the first that takes it.
        if (!Takes(tree, scene.GetFocused()))
        {
            scene.Focus(First(tree));
        }

        if (const std::optional<Point> pointer = input.GetPointer(); pointer && (input.IsPointerMoved() || input.IsClicked()))
        {
            const NodeID hit = Under(tree, *pointer);
            if (hit)
            {
                const bool clicked = input.IsClicked();
                input.ConsumePointer();
                scene.Focus(hit);
                if (clicked && scene.GetFocused() == hit)
                {
                    Select(scene, hit);
                    return;
                }
            }
        }

        if (!scene.GetFocused())
        {
            return;
        }
        for (const Way& way : Ways)
        {
            if (!input.Pressed(way.Action))
            {
                continue;
            }
            input.Consume(way.Action);
            const NodeID from = scene.GetFocused();
            const Selectable* focused = FindSelectable(tree, from);
            if (!focused)
            {
                return;
            }
            if (const NodeID to = Neighbour(tree, from, focused->*way.Named, way.Direction))
            {
                scene.Focus(to);
            }
        }
        if (input.Pressed(MenuAction::Confirm) && scene.GetFocused())
        {
            input.Consume(MenuAction::Confirm);
            Select(scene, scene.GetFocused());
        }
    }
}
