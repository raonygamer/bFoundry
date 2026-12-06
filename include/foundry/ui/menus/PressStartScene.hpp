#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/PageScene.hpp>

#include <string>
#include <string_view>

namespace foundry::ui
{
    class PageScripts;
}

namespace foundry::ui::widgets
{
    class MovieClip;
}

namespace foundry::ui::menus
{
    // The title screen, in place of the PressStart page: the BLACK logo, the legal text and
    // "PRESS START" blinking under the selector, from the movie's own artwork and motion
    // (MovieClip). It does what the page's script did:
    // - as it shows, plays the opening sound and asks the front end for its film, looped,
    //   and for the attract mode;
    // - once the opening has played, opens the selector, gives the start press its action
    //   (on Xbox, the StartBootCheckProfile native; elsewhere, the IntroCredits page) and
    //   calls ListenForPlayer(0), with which the game takes the next start press of any
    //   controller as the player's;
    // - takes that press, the front end's Confirm, by running the action, with the select
    //   sound;
    // - plays its closing as the front end lets it go.
    // See docs/native-menus.md.
    class FOUNDRY_API PressStartScene : public PageScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "PressStart";

        explicit PressStartScene(PageScripts& scripts);

        // Whether the movie's data is loaded, which the scene draws from.
        bool ready() const noexcept;

        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    private:
        // The movie's opening has played: the press has its action.
        void opened();
        void confirm(const fixes::layout::FrontEnd& frontEnd);

        PageScripts& m_Scripts;
        widgets::MovieClip* m_Clip = nullptr;
        bool m_Prepared = false;
        bool m_Released = false;
        bool m_PlayedOut = false;
        // What the start press does once set: a native, or else a page.
        std::string m_Native;
        std::string m_Page;
    };
}
