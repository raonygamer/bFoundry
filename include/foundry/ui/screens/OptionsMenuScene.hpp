#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MenuPageScene.hpp>

#include <array>
#include <memory>
#include <string_view>

namespace foundry::ui::screens
{
    // The front end's options, in place of the optionsmenuxbox movie: under the logo, its
    // title and a row for each of the game's setup pages, which Confirm opens, and the
    // SELECT, CONFIRM and BACK prompts, brought in by the options' TextAnim. Back has the
    // game keep the settings where they changed (StartAutosaveSettings), which goes back.
    // See docs/front-end-pages.md.
    class FOUNDRY_API OptionsMenuScene final : public MenuPageScene
    {
    public:
        // The front end's name for the movie, in its container.
        static constexpr std::string_view Movie = "optionsmenuxbox";

        // The pages the rows open, top to bottom, as the movie's PagePrepare sets them.
        static constexpr std::array<std::string_view, 4> Pages = { "ControllerSetup", "SoundSetupXbox", "PictureSetupXbox", "ProfileOptions" };

        static std::unique_ptr<PageScene> make();

        OptionsMenuScene();

        void prepare(fixes::layout::FrontEnd& frontEnd) override;

    protected:
        bool confirm(fixes::layout::FrontEnd& frontEnd, std::size_t row) override;
        bool goBack(fixes::layout::FrontEnd& frontEnd) override;
    };
}
