#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // MISSION FAILED, in place of its page: CONTINUE MISSION, where the level allows it
    // (FE_LevelAllowContinue), RESTART MISSION and QUIT, which ask ConfirmWarning first. The
    // screen shakes as the title lands (Shake), and the buttons act once the opening has
    // played to them; until then Confirm plays the error sound. Back has nothing to do. See
    // docs/native-menus.md.
    class FOUNDRY_API MissionFailedScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "MissionFailed";

        // confirmation is what the scene asks of ConfirmWarning.
        MissionFailedScene(PageScripts& scripts, Confirmation& confirmation);

    protected:
        void prepare() override;

    private:
        // SetupButtons, from Main's frame where the buttons show.
        void setUpButtons();

        Confirmation& m_Confirmation;
        Button* m_Continue = nullptr;
        Button* m_Restart = nullptr;
        Button* m_Quit = nullptr;
    };
}
