#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

namespace bjit
{
    class Recompiler;
}

namespace foundry::ui::scene
{
    class Scene;
    class SceneManager;
}

namespace foundry::ui::screens
{
    // Shows the runtime's loading screen in place of the front end's loading_screen movie:
    // where the game loads that movie into the loading screen's level, it loads the empty
    // one in its place and pushes the scene, which it takes off as the game loads another
    // there, as the end of a change of the game's state does. Where the movie's texture is
    // not loaded, the movie shows as before. On the title's thread.
    class FOUNDRY_API LoadingScreen
    {
    public:
        // scenes outlives it.
        LoadingScreen(bjit::Recompiler& recompiler, scene::SceneManager& scenes);
        ~LoadingScreen();
        LoadingScreen(const LoadingScreen&) = delete;
        LoadingScreen& operator=(const LoadingScreen&) = delete;

    private:
        // A movie loads into the loading screen's level: whether the scene stands in for it.
        bool load(bool loadingScreen);
        void takeOff();

        scene::SceneManager& m_Scenes;
        hooks::OwnedHookGroup m_Hooks;
        scene::Scene* m_Shown = nullptr;
    };
}
