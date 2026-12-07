#pragma once

#include <foundry/Export.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/events/Event.hpp>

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

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;
    class PageScene;

    namespace scene
    {
        class SceneManager;
    }

    // Scenes in place of the front end's movies: its pages, at level 4, and its overlays, as
    // the loading screen at level 5. Where a scene is registered for a movie, the front end
    // loads the game's empty movie in its place, and the scene is made and pushed as the
    // movie would have loaded, and taken off once the level loads another movie, or for a
    // page once the front end stops. The front end runs a page as it ran the movie's, its
    // name, transitions and films included: the scene is prepared, takes the front end's
    // updates, and plays out as it is let go, the front end waiting for it as for the
    // movie's closing. See docs/front-end-pages.md. On the title's thread.
    class FOUNDRY_API FrontEndPageRegistry
    {
    public:
        // Takes the movie's name as the front end loads it, in title memory, for the game's
        // lookups (black::FrontEnd::findMovie): its "_wide" one on a widescreen TV where the
        // movie has one. May make none, as where what its scene draws from is not loaded:
        // the movie then loads as before.
        using Factory = std::function<std::unique_ptr<PageScene>(GPointer<const char> movie)>;

        static constexpr std::uint32_t PageLevel = 4;
        static constexpr std::uint32_t OverlayLevel = 5;
        static constexpr std::uint32_t LevelCount = 8;

        // All outlive it.
        FrontEndPageRegistry(bjit::Recompiler& recompiler, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes, events::EventBus& events);
        FrontEndPageRegistry(const FrontEndPageRegistry&) = delete;
        FrontEndPageRegistry& operator=(const FrontEndPageRegistry&) = delete;
        ~FrontEndPageRegistry();

        // Shows what factory makes in place of movie, by its name as the front end loads it,
        // as "PressStart" or "loading_screen", case ignored, from the next time the front end
        // loads it; replaces the factory movie had. The movie is not loaded, wide or not.
        void replace(std::string movie, Factory factory);
        // Gives movie back from the next time it loads, taking its scene off where it shows:
        // false where it had no factory. A mod that is reloadable removes its scenes in its
        // Stop.
        bool remove(std::string_view movie);

        // Whether movie has a scene in place of it.
        bool replaced(std::string_view movie) const noexcept;

        // While set, every movie loads as the game has it, its scene made in its place no
        // longer: for comparing them. From the next movie loaded.
        void setBypassed(bool bypassed) noexcept
        {
            m_Bypassed = bypassed;
        }

        bool bypassed() const noexcept
        {
            return m_Bypassed;
        }

        // The scene shown at level, or null.
        PageScene* shown(std::uint32_t level = PageLevel) const noexcept;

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
            PageScene* Shown = nullptr;
            bool Prepared = false;
        };

        const Entry* find(std::string_view movie) const noexcept;
        // As movie, loaded, the name at loaded, loads into level: whether a scene shows in its
        // place.
        bool load(std::uint32_t level, std::string_view movie, GPointer<const char> loaded);
        void update(fixes::layout::FrontEnd& frontEnd);
        // As the front end lets the page go: its scene plays out, and the front end waits.
        void leave(fixes::layout::FrontEnd& frontEnd);
        void frameEnded();
        // Takes the level's scene off; let go, it plays out first, where it does.
        void takeOff(Level& level, bool letGo = false);
        void takeOff(PageScene* shown);
        bool alive(const PageScene* shown) const noexcept;

        scene::SceneManager& m_Scenes;
        events::EventBus& m_Events;
        std::vector<Entry> m_Entries;
        std::array<Level, LevelCount> m_Levels;
        // Scenes let go that play out, taken off once they have.
        std::vector<PageScene*> m_Leaving;
        // Whether the front end waits for them: Leaving held at PlayingOut.
        bool m_HoldingLeave = false;
        bool m_Bypassed = false;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };

    // Published on the title's thread as the registry has made a scene in place of a movie,
    // before the scene is shown: mods may change what it shows, through its nodes.
    class PageSceneMade final : public events::EventOf<PageSceneMade>
    {
    public:
        static constexpr std::string_view Name = "foundry.page-scene.made";

        PageSceneMade(std::string_view movie, PageScene& scene) noexcept :
            Movie(movie),
            Scene(scene)
        {
        }

        // The movie's name as registered, "_wide" dropped, its case as the front end has it.
        const std::string_view Movie;
        PageScene& Scene;
    };
}
