#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace foundry::ui::menus
{
    // What ConfirmWarning's YES and NO do, as the page that opens it says: the movies'
    // FEConfirmYesGameCode and FEConfirmNoPage, which they keep in _global.
    struct Confirmation
    {
        // YES: a native, or a function.
        std::string YesNative;
        std::function<void()> Yes;
        // NO and Back: the page that asked.
        std::string NoPage;
        // Whether the front end's sounds are loaded in place of the mission's, as on the
        // title menu: the page's are then played by their numbers there.
        bool FrontEndSounds = false;
    };

    // ConfirmWarning, in place of its page: YES or NO under a title and a message the game
    // sets (&FE_CONFIRMTITLE, &FE_CONFIRMMESSAGE), NO first. See docs/native-menus.md.
    class FOUNDRY_API ConfirmWarningScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "ConfirmWarning";

        ConfirmWarningScene(PageScripts& scripts, Confirmation confirmation);

        // Opens ConfirmWarning for confirmation, kept in asked for the scene, as a page's
        // GoToRestartConfirm and GoToQuitConfirm do: the page, then SetupConfirmWarning with
        // setup, which sets the texts. False where the page could not be asked for.
        static bool ask(PageScripts& scripts, Confirmation& asked, Confirmation confirmation, std::string_view setup);
        // Sets its title and message to the game's strings of those ids, as
        // SetupConfirmWarning does with its own.
        static void setTexts(std::uint32_t title, std::uint32_t message);

    protected:
        void prepare() override;

    private:
        Confirmation m_Confirmation;
    };
}
