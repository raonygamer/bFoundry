#pragma once

#include <foundry/ui/PageScene.hpp>

namespace foundry::ui::screens
{
    // The title screen, PRESS START, in place of the front end's PressStart movie: its
    // behaviour as the movie has it, drawing nothing yet, so that the game's film shows
    // through. It asks for the front end's second film, looped, and the attract mode;
    // plays its opening, at the title screen's boost; then listens for any controller's
    // start, and on the press has the boot's profile check run. See
    // docs/front-end-pages.md.
    class PressStartScene final : public PageScene
    {
    public:
        void prepare(fixes::layout::FrontEnd& frontEnd) override;
        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // Milliseconds of the movie played since it opened, or since it was let go.
        float m_Played = 0.f;
        bool m_OpenSounded = false;
        bool m_Listening = false;
        bool m_Started = false;
        bool m_Released = false;
    };
}
