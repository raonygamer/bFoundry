#pragma once

#include <foundry/ui/screens/MenuPageScene.hpp>

#include <memory>

/// In-mission pages in BLACK's front end.
namespace foundry::ui::screens
{
    class Confirmations;

    /// Lets mods edit the ordered buttons of an incoming pause page on the title thread.
    class PauseMenuBuilding final : public events::EventOf<PauseMenuBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.pause-menu.building"; ///< Pause menu event name.

        /// Borrows the button list for the duration of the event.
        ///
        /// @param buttons Game actions in display order.
        explicit PauseMenuBuilding(std::vector<MenuButton>& buttons) noexcept :
            Buttons(buttons)
        {
        }

        std::vector<MenuButton>& Buttons; ///< Reorderable rows with stable IDs.
        std::size_t Focus = 0;            ///< Preferred initial row after editing.
    };

    /// PauseMenu in InGameOn, with the mission's current objective above the actions.
    ///
    /// @note PagePrepare calls SetCurrentObjectives and initially focuses Continue. Both Continue and
    ///       Back invoke ClosePauseMenu. The front end retains ownership of the paused simulation.
    class FOUNDRY_API PauseMenuScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "PauseMenu"; ///< Name used by the mission and its child pages.

        /// Publishes PauseMenuBuilding before laying out the buttons.
        ///
        /// @param confirmations Shared requests for ConfirmWarning.
        /// @return Pause page or null to retain Apt when the mission group is missing.
        static std::unique_ptr<PageScene> Make(const std::shared_ptr<Confirmations>& confirmations);

        /// Starts the shared page timeline with the controls hidden until the first active update.
        ///
        /// @param frontEnd Live pause group.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// Withholds input until the game has loaded the pause pages.
        ///
        /// @param frontEnd Owner of the loading flag and input.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    protected:
        /// Opens the chosen page or invokes its action.
        ///
        /// @param frontEnd Active pause group.
        /// @param row Index into the edited button list.
        /// @return Whether the press was accepted.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Resumes the mission independently of the menu's button order.
        ///
        /// @param frontEnd Active pause group.
        /// @return Whether BLACK accepted the close request.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        /// Builds the objective block and button list.
        ///
        /// @param design Layout with the edited button captions.
        /// @param entries Actions in display order.
        PauseMenuScene(const MenuPageDesign& design, std::vector<MenuButton> entries);

        std::vector<MenuButton> buttons; ///< Actions for this visit.
        scene::NodeID objective;         ///< Copy of the mission string, valid through release.
        scene::NodeID loading;           ///< Loading notice in place of the controls.
        bool ready = false;              ///< Whether this visit has populated the objective.
    };
}
