#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Node.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::ui::scene
{
    class NodeTree;
}

namespace foundry::ui::hud
{
    /// A plate of the title's panels and the light along its upper edge.
    struct PlateStyle
    {
        scene::Colour Fill;    ///< RGBA of the plate.
        scene::Colour Edge;    ///< RGBA of the light.
        bool Mirrored = false; ///< Whether left and right change places, as on the right of the picture.
    };

    /// Builds a plate that other nodes can be put on.
    ///
    /// @param tree Tree of the HUD's scene.
    /// @param parent Node receiving the plate.
    /// @param name Local name to copy.
    /// @param size Extent of the figures.
    /// @param plate The plate's figure.
    /// @param edge The light's figure.
    /// @param style Colours and side.
    /// @return A node of @p size with the children "plate" and "edge", overlaying those added later.
    FOUNDRY_API scene::NodeID AddPlate(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point size, std::shared_ptr<const scene::Path> plate, std::shared_ptr<const scene::Path> edge, const PlateStyle& style);

    /// Adds a node as large as what it draws or holds.
    ///
    /// @param tree Tree of the HUD's scene.
    /// @param parent Node receiving it.
    /// @param name Local name to copy.
    /// @param align Place in the space @p margin leaves, from zero to one on each axis.
    /// @param margin Space kept to the parent's edges.
    /// @return The node.
    FOUNDRY_API scene::NodeID AddFitted(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point align = {}, scene::Edges margin = {});

    /// Starts a movement on a node, in place of the one it was playing.
    ///
    /// @param tree Tree of the HUD's scene.
    /// @param node Node with an Animation.
    /// @param clip Movement to play from its start.
    FOUNDRY_API void PlayMovement(scene::NodeTree& tree, scene::NodeID node, std::shared_ptr<const scene::AnimationClip> clip);

    /// Shares a clip made of tracks.
    ///
    /// @param tracks Its tracks.
    /// @return The clip, as long as its last key.
    FOUNDRY_API std::shared_ptr<const scene::AnimationClip> Movement(std::vector<scene::AnimationTrack> tracks);
}
