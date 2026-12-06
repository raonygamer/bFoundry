#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The pause menu, in place of its page: CONTINUE, OBJECTIVES STATUS, RESTART MISSION,
    // OPTIONS and QUIT under the current objective (&FE_CURRENTOBJECTIVE), which it asks the
    // game for (SetCurrentObjectives). CONTINUE and Back close it; RESTART and QUIT ask
    // ConfirmWarning first. While the game still loads the pause menus' other pages
    // (FELoadingPauseMenus), it shows the loading message in place of the selector and
    // prompts. See docs/native-menus.md.
    class FOUNDRY_API PauseMenuScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "PauseMenu";

        // confirmation is what the scene asks of ConfirmWarning.
        PauseMenuScene(PageScripts& scripts, Confirmation& confirmation);

        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;

    protected:
        void prepare() override;

    private:
        // ShowLoadingMessage and HideLoadingMessage.
        void showLoading(bool shown);

        Confirmation& m_Confirmation;
        bool m_Loading = false;
    };
}
