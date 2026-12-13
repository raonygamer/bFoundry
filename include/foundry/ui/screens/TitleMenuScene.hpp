#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/ui/screens/TitleMenu.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::screens
{
    /// Replaces both title menu movies and lets mods edit their buttons through TitleMenuBuilding.
    ///
    /// Below the logo, each row dispatches its own action. The footer shows SELECT, CONFIRM and QUIT. Back and
    /// the added QUIT button ask for confirmation. The menu loops the second film and enables attract mode. See
    /// docs/front-end-pages.md.
    class FOUNDRY_API TitleMenuScene final : public MenuPageScene
    {
    public:
        /// Movie used by a profile that has played.
        static constexpr std::string_view ContinueMovie = "blacktitlemenu";
        static constexpr std::string_view NewProfileMovie = "blacktitlemenu2"; ///< Movie used by a new profile.

        /// Publishes TitleMenuBuilding and uses the buttons and initial focus left by subscribers.
        ///
        /// @param events Bus for synchronous button edits.
        /// @param set Profile-specific button set.
        /// @param confirmations Non-null shared request storage retained by the quit handler.
        /// @param exit Optional action invoked only after a positive confirmation.
        /// @return New page with a confirmation step for quitting.
        static std::unique_ptr<PageScene> Make(events::EventBus& events, TitleMenuSet set, std::shared_ptr<Confirmations> confirmations, std::function<void()> exit);

        /// Builds a title page from the edited button list.
        ///
        /// @param menuButtons Rows and their actions in display order.
        /// @param initialFocus Zero-based preferred row.
        /// @param quitHandler Callback retained for Back.
        TitleMenuScene(std::vector<MenuButton> menuButtons, std::size_t initialFocus, MenuCallback quitHandler);

        /// Requests the looping second film, enables attract mode and starts the opening.
        ///
        /// @param frontEnd Front end that loaded this page.
        void Prepare(black::FrontEnd& frontEnd) override;

    protected:
        /// Opens a destination or invokes the selected callback.
        ///
        /// @param frontEnd Live front end.
        /// @param row Zero-based button position.
        /// @return False for an invalid row, empty callback or declined action.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Requests the same quit confirmation as the default QUIT button.
        ///
        /// @param frontEnd Live front end.
        /// @return True if the quit handler exists and accepts the request.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        std::vector<MenuButton> buttons; ///< Edited title menu actions in row order.
        MenuCallback quit;               ///< Back action retained independently of the editable button list.
    };
}
