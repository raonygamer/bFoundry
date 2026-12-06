#pragma once

#include <foundry/ui/scene/Scene.hpp>

#include <bjit/Memory.hpp>

namespace foundry::ui::screens
{
    // The loading screen: bullets flying up across the screen and glinting, as the front
    // end's loading_screen movie has them, the display's size whatever UI SCALE.
    class LoadingScene final : public scene::Scene
    {
    public:
        // texture is the Direct3D header of the movie's texture page, of the bullet and its
        // glint.
        explicit LoadingScene(bjit::Address texture);
    };
}
