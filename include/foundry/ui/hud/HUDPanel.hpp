#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/hud/HUDState.hpp>
#include <foundry/ui/scene/Node.hpp>

#include <memory>
#include <string>

namespace foundry::ui::scene
{
    class NodeTree;
}

namespace foundry::ui::hud
{
    /// One part of the player's HUD: the nodes it is made of and how they follow the player.
    ///
    /// Sizes are in pixels of a picture 480 lines high at a UI SCALE of 1.
    class FOUNDRY_API HUDPanel
    {
    public:
        /// Releases the panel after its nodes.
        virtual ~HUDPanel() = default;
        /// Keeps a panel with the one entry that owns it.
        HUDPanel(const HUDPanel&) = delete;
        /// Prevents replacing a panel whose nodes are built.
        HUDPanel& operator=(const HUDPanel&) = delete;

        /// Builds its nodes, once, before the first Update.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param panel Empty node placed by the panel's entry, which fits what is built in it.
        virtual void Construct(scene::NodeTree& tree, scene::NodeID panel) = 0;

        /// Brings its nodes up to date, each frame the HUD shows.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param state What the player has now.
        /// @param seconds Time since the last call, zero for the first.
        virtual void Update(scene::NodeTree& tree, const HUDState& state, float seconds) = 0;

    protected:
        /// Leaves construction to the derived panel.
        HUDPanel() = default;
    };

    /// Where a panel stands in the HUD.
    struct HUDPanelEntry
    {
        std::string ID;                  ///< Stable name, which is also its node's.
        scene::Point Align;              ///< Place in the picture, from zero at the top left to one at the bottom right.
        scene::Edges Margin;             ///< Space kept to the picture's edges.
        std::unique_ptr<HUDPanel> Panel; ///< What is shown there.
    };
}
