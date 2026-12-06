#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/WidgetScene.hpp>

#include <string_view>

namespace foundry::fixes::layout
{
    struct FrontEnd;
}

namespace foundry::ui
{
    // A scene in place of one of the front end's movies (PageScenes) that runs as the movie
    // did: it takes the front end's update, with the press the front end has read for the
    // frame, as the movie's Update took FEInputId, and plays out as the front end lets it go,
    // as the movie's Release did. Its input is the front end's, not the scene stack's, so
    // that the game's controller handling (the player's port, the start press) stays the
    // game's: Back does not close it. See docs/native-menus.md. On the title's thread.
    class FOUNDRY_API PageScene : public widgets::WidgetScene
    {
    public:
        PageScene();

        // Each update of the front end while it is shown at its level and not let go, after
        // the front end has read the frame's press into frontEnd.Input and before the page
        // runs.
        virtual void frontEndUpdate(fixes::layout::FrontEnd&)
        {
        }

        // The game has called the movie's script function, as FmvHasFinished once the
        // page's film is done (AptCallFunction), while it is shown.
        virtual void called(std::string_view)
        {
        }

        // The front end has let it go, as it loads another movie into its level: true where
        // it plays out, and stays shown until playedOut(), under what comes next.
        virtual bool release()
        {
            return false;
        }

        virtual bool playedOut() const
        {
            return true;
        }
    };
}
