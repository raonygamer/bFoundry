#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The title screen, in place of the PressStart page: the BLACK logo, the legal text and
    // "PRESS START" blinking under the selector, its one button. Beyond the menu's own
    // (MenuScene), it does what the page's script did:
    // - asks the front end for its film, looped, and for the attract mode;
    // - once the opening has played, opens the selector, gives the start press its action
    //   (on Xbox, the StartBootCheckProfile native; elsewhere, the IntroCredits page) and
    //   calls ListenForPlayer(0), with which the game takes the next start press of any
    //   controller as the player's.
    // Its opening plays faster, as the title screen's does (interface::MenuTiming). See
    // docs/native-menus.md.
    class FOUNDRY_API PressStartScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "PressStart";

        explicit PressStartScene(PageScripts& scripts);

    protected:
        void prepare() override;

    private:
        // The movie's opening has played: the press has its action.
        void opened();

        Button* m_Button = nullptr;
    };
}
