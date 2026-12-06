#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The title menu, in place of its pages: the one with a profile's progress
    // (BlackTitleMenu: CONTINUE MISSION, OPTIONS, OPERATOR PROFILE) and the one without
    // (BlackTitleMenu2: START MISSION, OPTIONS), from their movies' artwork and motion. Its
    // buttons open their pages, as the pages' scripts set them: the mission select, the
    // difficulty, the options (the Xbox's, on Xbox) and the operator's profile. It asks the
    // front end for its film, looped, and for the attract mode. As the runtime's own, it
    // has QUIT under the last row, which opens the game's ConfirmWarning page, as Back does
    // (ui::TitleMenu asks and answers it). See docs/native-menus.md.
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

        TitleMenuScene(PageScripts& scripts, Kind kind);

    protected:
        void prepare() override;

    private:
        Kind m_Kind;
    };
}
