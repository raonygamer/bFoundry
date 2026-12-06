#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bjit
{
    class Recompiler;
}

namespace foundry::fixes::layout
{
    struct FrontEnd;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;

    namespace scene
    {
        class Scene;
        class SceneManager;
    }

    // Scenes in place of the front end's movies: its pages, at level 4, and its overlays, as
    // the loading screen at level 5. Where a scene is registered for a movie, the front end
    // loads the empty movie in its place, and the scene is made and pushed as the movie
    // would have loaded, the game given the movie's sounds as Apt gives them, and taken off
    // once the level loads another movie or the front end goes. The front end runs a page as it runs a movie's, its name, transitions and films
    // included. A PageScene takes the front end's updates while shown and plays out as it is
    // let go, the front end waiting for it as for the movie's closing. See docs/native-menus.md. On the title's thread.
    class FOUNDRY_API PageScenes
    {
    public:
        // A factory may make none, as where what its scene draws from is not loaded: the
        // movie then loads as before.
        using Factory = std::function<std::unique_ptr<scene::Scene>()>;

        static constexpr std::uint32_t PageLevel = 4;
        static constexpr std::uint32_t OverlayLevel = 5;
        static constexpr std::uint32_t LevelCount = 8;

        PageScenes(bjit::Recompiler& recompiler, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes);
        PageScenes(const PageScenes&) = delete;
        PageScenes& operator=(const PageScenes&) = delete;
        ~PageScenes();

        // Shows what factory makes in place of movie, by its name as the front end loads it,
        // as "PressStart" or "Loading_screen", from the next time the front end loads it;
        // replaces the factory movie had. The movie is not loaded, wide or not.
        void replace(std::string movie, Factory factory);
        // Gives movie back from the next time it loads, taking its scene off where it shows:
        // false where it had no factory. A mod that is reloadable removes its scenes in its
        // Stop.
        bool remove(std::string_view movie);

        // Whether movie has a scene in place of it.
        bool replaced(std::string_view movie) const noexcept;

        // The scene shown at level, or null.
        scene::Scene* shown(std::uint32_t level = PageLevel) const noexcept;

    private:
        struct Entry
        {
            std::string Movie;
            Factory Make;
        };

        // What a level shows: the movie last loaded there, and the scene made for it, which
        // may have closed itself.
        struct Level
        {
            std::string Movie;
            scene::Scene* Shown = nullptr;
        };

        const Entry* find(std::string_view movie) const noexcept;
        // As movie loads into level: whether a scene shows in its place.
        bool load(std::uint32_t level, std::string_view movie);
        // What Apt's load of the movie left the game that the empty movie does not: each
        // sound of the movie and of those it imports, handed to the game's LoadSound, which
        // keeps the numbers its natives play.
        static void loadSounds(std::string_view movie);
        // As the front end lets the page go: its scene plays out, and the front end waits.
        void leave(fixes::layout::FrontEnd& frontEnd);
        // Takes the level's scene off; a PageScene let go plays out first, where it does.
        void takeOff(Level& level, bool letGo = false);
        void takeOff(scene::Scene* shown);

        scene::SceneManager& m_Scenes;
        std::vector<Entry> m_Entries;
        std::array<Level, LevelCount> m_Levels;
        // PageScenes let go that play out, taken off once they have.
        std::vector<scene::Scene*> m_Leaving;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
