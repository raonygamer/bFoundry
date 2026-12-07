#pragma once

#include <foundry/ui/scene/Scene.hpp>

#include <bjit/Memory.hpp>

namespace foundry::ui::screens
{
    // The loading screen: bullets flying up across the screen and glinting, the display's
    // size whatever UI SCALE, and LOADING over a line with squares running along its end,
    // which UI SCALE sizes, as the front end's loading_screen movie has them.
    class LoadingScene final : public scene::Scene
    {
    public:
        // texture is the Direct3D header of the movie's texture page, of the bullet and its
        // glint.
        explicit LoadingScene(bjit::Address texture);

        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // The game's font for LOADING, set as soon as the game has it.
        bool setFont();

        scene::NodeID m_Label;
        bool m_HasFont = false;
    };
}
