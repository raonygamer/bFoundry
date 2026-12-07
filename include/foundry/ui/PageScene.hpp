#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/ui/scene/Scene.hpp>

namespace foundry::fixes::layout
{
    struct FrontEnd;
}

namespace foundry::ui
{
    // A scene in place of one of the front end's movies (FrontEndPageRegistry), which the
    // front end runs as it ran the movie: it is prepared as the front end loads the page,
    // takes the front end's update with the press the front end has read for the frame,
    // and plays out as the front end lets it go. Its input is the front end's, not the
    // stack's, so that the game's controller handling (the player's port, the start press)
    // stays the game's: it is not modal, and Back does not close it. It calls the game's
    // natives and sets its variables directly. See docs/front-end-pages.md. On the title's
    // thread.
    class FOUNDRY_API PageScene : public scene::Scene
    {
    public:
        // Once the front end has loaded it as its page, where the movie's PagePrepare ran.
        // Not for an overlay, as the loading screen.
        virtual void prepare(fixes::layout::FrontEnd&)
        {
        }

        // Each update of the front end while it is shown and not let go, after the front end
        // has read the frame's press into frontEnd.Input and before the page runs.
        virtual void frontEndUpdate(fixes::layout::FrontEnd&)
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

    protected:
        PageScene();

        // Plays one of the front end's sounds.
        static void play(black::FrontEnd::Sound sound);

        // The milliseconds a page's movie advances by in delta seconds, at the menus' speed;
        // boosted as the title screen's opening is (interface::MenuTiming). Whether pages'
        // movies play at all is interface::MenuTiming::animations().
        static float movieMilliseconds(float delta, bool boosted = false);
    };
}
