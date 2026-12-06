#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/WidgetScene.hpp>

#include <string_view>

namespace foundry::ui::widgets
{
    class MovieClip;
}

namespace foundry::ui::menus
{
    // The loading screen, in place of the loading_screen movie the front end shows over a
    // change of the game's state: its casings falling past "LOADING", from the movie's own
    // artwork and motion (MovieClip), and looping as the movie's script loops it. It takes
    // no input. See docs/native-menus.md.
    class FOUNDRY_API LoadingScene : public widgets::WidgetScene
    {
    public:
        // The movie it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "Loading_screen";

        LoadingScene();

        // Whether the movie's data is loaded, which the scene draws from.
        bool ready() const noexcept;

    private:
        widgets::MovieClip* m_Clip = nullptr;
    };
}
