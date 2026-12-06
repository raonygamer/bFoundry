#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace runner
{
    class Presentation;
}

namespace foundry::ui::menus
{
    // The title menu, in place of its pages: the one with a profile's progress
    // (BlackTitleMenu: CONTINUE MISSION, OPTIONS, OPERATOR PROFILE) and the one without
    // (BlackTitleMenu2: START MISSION, OPTIONS), from their movies' artwork and motion. Its
    // buttons open their pages, as the pages' scripts set them: the mission select, the
    // difficulty, the options (the Xbox's, on Xbox) and the operator's profile. It asks the
    // front end for its film, looped, and for the attract mode. As the runtime's own, it
    // has QUIT under the last row, which asks ConfirmWarning, as Back does, whose YES asks
    // bRunner to end the game. See docs/native-menus.md.
    class FOUNDRY_API TitleMenuScene : public MenuScene
    {
    public:
        enum class Kind
        {
            // With a profile's progress.
            Continue,
            // Without.
            Start,
        };

        // The pages it stands in for, as the front end loads them.
        static constexpr std::string_view ContinueMovie = "BlackTitleMenu";
        static constexpr std::string_view StartMovie = "BlackTitleMenu2";

        // confirmation is what the scene asks of ConfirmWarning; presentation ends the game,
        // without which there is no QUIT.
        TitleMenuScene(PageScripts& scripts, Kind kind, Confirmation& confirmation, runner::Presentation* presentation);

    protected:
        void prepare() override;

    private:
        // QUIT and Back: ConfirmWarning, with the quit texts.
        void askQuit();

        Kind m_Kind;
        Confirmation& m_Confirmation;
        runner::Presentation* m_Presentation;
    };
}
