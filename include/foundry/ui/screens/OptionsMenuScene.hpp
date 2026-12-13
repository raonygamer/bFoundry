#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MenuPageScene.hpp>

#include <array>
#include <memory>
#include <string_view>

namespace foundry::ui::screens
{
    /// Replaces optionsmenuxbox with its logo, heading, setup rows and SELECT, CONFIRM and BACK prompts revealed
    /// by TextAnim. Confirm opens a setup page and Back asks StartAutosaveSettings to save changes before
    /// returning. See docs/front-end-pages.md.
    class FOUNDRY_API OptionsMenuScene final : public MenuPageScene
    {
    public:
        /// Container key of the Xbox options movie in FEMain.
        static constexpr std::string_view Movie = "optionsmenuxbox";

        /// Destinations in row order.
        ///
        /// @note BLACK's optionsmenuxbox PagePrepare assigns controller, sound, picture and profile setup in this
        ///       order.
        static constexpr std::array<std::string_view, 4> Pages = { "ControllerSetup", "SoundSetupXbox", "PictureSetupXbox", "ProfileOptions" };

        /// Creates a replacement for the options movie.
        ///
        /// @return Owned page ready for the scene stack.
        static std::unique_ptr<PageScene> Make();

        /// Builds the four setup rows, heading and prompts.
        OptionsMenuScene();

        /// Requests the looping options film and starts the menu opening.
        ///
        /// @param frontEnd Front end that loaded the page.
        void Prepare(black::FrontEnd& frontEnd) override;

    protected:
        /// Opens the selected setup page.
        ///
        /// @param frontEnd Live front end.
        /// @param row Zero-based index into Pages.
        /// @return False for an invalid row or rejected transition.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Asks the game to save changed settings and return.
        ///
        /// @note SelectBack calls StartAutosaveSettings at 0x114E00, which goes back immediately for unchanged
        ///       settings.
        /// @param frontEnd Front end supplying the native parameters.
        /// @return True if dispatched, false for a pending script call or unavailable native.
        bool GoBack(black::FrontEnd& frontEnd) override;
    };
}
