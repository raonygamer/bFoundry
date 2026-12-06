#include <foundry/ui/menus/OperatorProfileScene.hpp>

#include <foundry/ui/PageScripts.hpp>

#include <string>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "operatorprofile";
        // The films behind the page, as it sets them.
        constexpr std::int32_t Film = 2;
        constexpr std::int32_t LoopFilm = 1;
    }

    OperatorProfileScene::OperatorProfileScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void OperatorProfileScene::prepare()
    {
        // Its button has no action: Confirm goes back, as Back does.
        setFocus(addButton("Main.Ok_Text"));
        setPageBack("blacktitlemenu");
        scripts().call("SetupOperatorProfileStrings");
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", LoopFilm);
    }
}
