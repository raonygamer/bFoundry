#pragma once

#include <foundry/ui/screens/MenuPageScene.hpp>
#include <foundry/ui/screens/MissionBanner.hpp>

namespace foundry::ui::screens
{
    class Confirmations;

    /// Mission failure choices, published before the banner and buttons are built.
    struct MissionFailedBuilding final : events::EventOf<MissionFailedBuilding>
    {
        static constexpr std::string_view Name = "foundry.mission-failed.building"; ///< Event bus key.
        std::vector<MenuButton> Buttons;                                            ///< Continue, restart and quit in display order. Mods may contribute more.
        std::string Focus;                                                          ///< ID of the preferred action.
        bool CanContinue = false;                                                   ///< The game has a checkpoint for this mission.
    };

    /// InGameOn mission failure sequence followed by the checkpoint and mission commands.
    class FOUNDRY_API MissionFailedScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "MissionFailed"; ///< Front end movie name.

        /// Creates the actions for the active mission, with confirmations returning to this page.
        ///
        /// @param confirmations Shared warning destination.
        /// @return Scene or null to preserve the game when its mission group is unavailable.
        static std::unique_ptr<PageScene> Make(const std::shared_ptr<Confirmations>& confirmations);

        /// Waits for Main.SetupButtons before dispatching input.
        ///
        /// @param frontEnd Active front end.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Builds the rail menu and starts with its large announcement.
        ///
        /// @param design Page text and focus.
        /// @param menu Edited mission choices and checkpoint state.
        MissionFailedScene(const MenuPageDesign& design, MissionFailedBuilding menu);

        /// Advances the banner, then lets the shared menu play its entrance.
        ///
        /// @param time Current scene clock.
        /// @param input Unclaimed pointer input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Dispatches an enabled mission button.
        ///
        /// @param frontEnd Active front end.
        /// @param row Chosen button.
        /// @return Whether the game accepted the action.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        std::vector<MenuButton> buttons; ///< Final action list.
        MissionBanner banner;            ///< Failure caption beneath the moving rulers.
        float frame = 0.f;               ///< Movie clock through the opening sequence.
    };
}
