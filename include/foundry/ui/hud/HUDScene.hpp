#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/hud/HUDPanel.hpp>
#include <foundry/ui/scene/Scene.hpp>

#include <optional>
#include <string_view>
#include <vector>

namespace foundry::ui::hud
{
    /// The player's HUD of one level, under every screen and without input.
    ///
    /// @see HUDSurface, docs/hud.md
    class FOUNDRY_API HUDScene final : public scene::Scene
    {
    public:
        /// Takes the panels as HUDBuilding's handlers left them.
        ///
        /// @param entries Panels from the bottom up. Those without a panel are left out.
        explicit HUDScene(std::vector<HUDPanelEntry> entries);

        /// Shows the HUD over the frame being finished.
        ///
        /// @param current What the player has.
        /// @param fade Red, green, blue and opacity of what covers the HUD.
        void Show(const HUDState& current, scene::Colour fade);
        /// Leaves the HUD undrawn, and its panels as they are, until the next Show.
        void Hide();

        /// Finds the node a panel was built in.
        ///
        /// @param id The entry's stable name.
        /// @return The node, or none.
        scene::NodeID FindPanel(std::string_view id) const noexcept;

    private:
        /// Builds the panels and publishes HUDOpened.
        void Enter() override;
        /// Updates the panels while shown.
        ///
        /// @param time Time since the last frame.
        void Update(const scene::FrameTime& time, scene::SceneInput&) override;

        std::vector<HUDPanelEntry> panels; ///< Panels in drawing order.
        scene::NodeID canvas;              ///< Parent of every panel, which carries the title's fade.
        std::optional<HUDState> state;     ///< What the shown frame reads, empty while hidden.
        bool started = false;              ///< Whether the panels have been updated before.
    };
}
