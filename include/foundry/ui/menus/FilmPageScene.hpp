#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace foundry::ui::menus
{
    // A page that only plays one of the front end's films, once, and shows nothing of its
    // own: the boot films, the intro credits, BLACK's intro and the film player, in place
    // of their pages. Beyond the menu's own (MenuScene), it does what the page's script
    // did: asks the front end for its film, not looped, where it names one; gives Confirm
    // its one button's action, which skips the film; and, once the game says the film is
    // done (FmvHasFinished), goes on, as the game says it once the page has prepared. See
    // docs/native-menus.md.
    class FOUNDRY_API FilmPageScene : public MenuScene
    {
    public:
        // What one of the pages does.
        struct Page
        {
            // The page it stands in for, as the front end loads it.
            std::string_view Movie;
            // Apt's name for its movie, in FEMain.bin.
            std::string_view MovieName;
            // The button's clip, which the movie does not have; none where empty.
            std::string_view Button;
            // The film it asks for (FECurrentFmv), not looped; none where NoFilm, the film
            // the game has asked for playing.
            std::int32_t Film;
            // What Confirm does: the native it calls.
            std::string_view Skip;
            // Whether Skip is the button's native (actionSelectGameCode), or else a function
            // of the page's calling it (actionSelectFunction and TriggerGamecode).
            bool SkipIsNative;
            // Once the film is done: the page it opens, or else the native it calls, with
            // NextParameter where that is not empty.
            std::string_view NextPage;
            std::string_view NextNative;
            std::string_view NextParameter;
        };

        static constexpr std::int32_t NoFilm = -1;

        static constexpr Page BootSequence = { "BootSequence", "bootsequence", {}, 1, "DebugGoToTitleMenu", true, "PressStart", {}, {} };
        static constexpr Page IntroCredits = { "IntroCredits", "introcredits", {}, 6, "SkipIntroCredits", true, "BlackIntroSequence", {}, {} };
        static constexpr Page BlackIntroSequence = { "BlackIntroSequence", "blackintrosequence", "Main.BlackIntroSequence_Text", 4, "StartMainMenuSkip", false, {}, "StartMainMenu", {} };
        // The game's films between missions and of the extras, the game having asked for
        // the film before the page.
        static constexpr Page FmvPlayer = { "FMVPlayer", "fmvplayer", {}, NoFilm, "TriggerFMVDone", true, {}, "TriggerFMVDone", "1" };
        static constexpr std::array Pages = { BootSequence, IntroCredits, BlackIntroSequence, FmvPlayer };

        FilmPageScene(PageScripts& scripts, const Page& page);

        void called(std::string_view function) override;

    protected:
        void prepare() override;

    private:
        const Page& m_Page;
    };
}
