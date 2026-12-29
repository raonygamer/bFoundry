#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/UpdatePrompt.hpp>

#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui::screens
{
    /// A native menu page for a runner release or a user-requested check.
    class FOUNDRY_API UpdateScene final : public MenuPageScene
    {
    public:
        /// @param controller Runtime-owned update preferences and worker.
        /// @param destination Restores exactly the title menu or settings page that opened this scene.
        UpdateScene(UpdatePrompt& controller, UpdatePrompt::Destination destination);

        /// @param front Holds off attract mode while an update is in progress.
        void FrontEndUpdate(black::FrontEnd& front) override;

    private:
        /// @param controller Source of release metadata.
        /// @param destination Page to restore on dismissal.
        /// @param state Single snapshot used for both layout and input dispatch.
        UpdateScene(UpdatePrompt& controller, UpdatePrompt::Destination destination, updates::Phase state);

        /// Refreshes the preference next to the last offer row.
        void RefreshToggle();
        /// @param front Current front end.
        /// @param row Selected update command.
        /// @return Whether the selection was accepted.
        bool Confirm(black::FrontEnd& front, std::size_t row) override;
        /// @param front Current front end.
        /// @return Whether the user can cancel or leave this page.
        bool GoBack(black::FrontEnd& front) override;
        /// @param front Front end supplying the input.
        /// @param input Current menu command.
        /// @param shortcut Unused shortcut slot.
        /// @return Whether horizontal movement changed a setting.
        bool HandleInput(black::FrontEnd& front, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        UpdatePrompt& prompt;           ///< User preferences and asynchronous work.
        UpdatePrompt::Destination back; ///< Factory of the previous menu.
        updates::Phase shown;           ///< Layout accepting input on this frame.
        bool leaving = false;           ///< Only one transition may be queued.
    };
}
