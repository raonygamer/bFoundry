#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/ui/PageScene.hpp>

#include <bjit/guest/Memory.hpp>

#include <memory>
#include <string_view>

namespace foundry::ui::screens
{
    // The loading screen: bullets flying up across the screen and glinting, the display's
    // size whatever UI SCALE, and LOADING over a line with squares running along its end,
    // which UI SCALE sizes, as the front end's loading_screen movie has them, in its place.
    class FOUNDRY_API LoadingScene final : public PageScene
    {
    public:
        // The front end's name for the movie, in Loading.bin.
        static constexpr std::string_view Movie = "loading_screen";

        // For the movie, as the front end loads it; null where its texture is not loaded: the
        // movie then shows as before.
        static std::unique_ptr<PageScene> make(GPointer<const char> movie);

        // texture is the Direct3D header of the movie's texture page, of the bullet and its
        // glint.
        explicit LoadingScene(bjit::guest::Address texture);

        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // The game's font for LOADING, set as soon as the game has it.
        bool setFont();

        scene::NodeID m_Label;
        GameStringText m_LabelText;
        bool m_HasFont = false;
    };
}
