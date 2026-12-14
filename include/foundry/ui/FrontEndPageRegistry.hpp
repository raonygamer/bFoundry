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

namespace bjit::guest
{
    class Machine;
}

namespace black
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

    /// Substitutes scenes for front end movies while keeping the game's page names, transitions and films.
    ///
    /// On a successful substitution Apt loads the empty movie. The scene takes updates and can play out during a
    /// page transition. Loading over an occupied level removes its scene immediately. Stopping the front end also
    /// removes the page, but overlays such as the loading screen stay until replaced. See
    /// docs/front-end-pages.md.
    ///
    /// @note Use on the title's thread. BLACK loads pages into _level4 and the loading screen into _level5
    ///       through aptLoadMovie.
    class FOUNDRY_API FrontEndPageRegistry
    {
    public:
        /// Makes a replacement or returns null to load the original movie.
        ///
        /// @note Receives the borrowed name in title memory, including the _wide suffix when present. Pass it
        ///       unchanged to black::FrontEnd::FindMovie for the game's resource lookups.
        using Factory = std::function<std::unique_ptr<PageScene>(GPointer<const char> movie)>;

        static constexpr std::uint32_t PageLevel = 4;    ///< Level that receives page preparation and release.
        static constexpr std::uint32_t OverlayLevel = 5; ///< Level for the loading screen during state changes.
        static constexpr std::uint32_t LevelCount = 8;   ///< Number of Apt levels tracked, starting at zero.

        /// Installs movie substitution and page lifecycle callbacks where the corresponding game code is
        /// available.
        ///
        /// @note All services must outlive the registry. Construct before the title runs and retain until
        ///       callbacks stop. BLACK passes the level path in EAX and pushes the movie name at both the loader
        ///       (0x122330) and the empty load after a state change (0x20D392).
        /// @param machine Machine whose Apt loader and transition checks are hooked.
        /// @param frontEnd Source of updates after the game reads input.
        /// @param frameEnd Source of cleanup callbacks after drawing.
        /// @param sceneManager Owner of the scenes shown in place of movies.
        /// @param eventBus Publishes each scene before it is pushed.
        FrontEndPageRegistry(bjit::guest::Machine& machine, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& sceneManager, events::EventBus& eventBus);
        /// Keeps the installed hooks bound to one registry.
        FrontEndPageRegistry(const FrontEndPageRegistry&) = delete;
        /// Prevents replacing a registry targeted by live callbacks.
        FrontEndPageRegistry& operator=(const FrontEndPageRegistry&) = delete;
        /// Removes remaining scenes, including pages still playing out.
        ~FrontEndPageRegistry();

        /// Registers or replaces the factory used from the next load, including widescreen loads.
        ///
        /// @param movie Base name such as PressStart or loading_screen, ignoring ASCII case.
        /// @param factory Stored callback that may decline a load.
        void Replace(std::string movie, Factory factory);
        /// Replaces a hidden overlay when the game shows it. Hiding it retires the scene.
        ///
        /// @note Use for overlays whose content becomes available after the initial load.
        ///       The factory cannot retain guest load arguments. It runs once per visible interval.
        /// @param movie Base movie name.
        /// @param factory Creates an overlay when its level becomes visible.
        void ReplaceOnShow(std::string movie, std::function<std::unique_ptr<PageScene>()> factory);

        /// Drops the registration and takes its scene off any matching level.
        ///
        /// @note Reloadable mods remove their registrations in Stop.
        /// @param movie Registered base name, ignoring ASCII case.
        /// @return False if the name had no registration.
        bool Remove(std::string_view movie);

        /// Checks for a callable factory even while substitution is bypassed.
        ///
        /// @param movie Base name without the widescreen suffix.
        /// @return True if a factory is registered and nonempty.
        bool IsReplaced(std::string_view movie) const noexcept;

        /// Switches future loads between original movies and registered scenes for comparison.
        ///
        /// @param bypassing True to load every original movie, leaving current scenes alone.
        void SetBypassed(bool bypassing) noexcept
        {
            bypassed = bypassing;
        }

        /// Checks how the next movie load will be handled.
        ///
        /// @return True while the registry ignores factories.
        bool IsBypassed() const noexcept
        {
            return bypassed;
        }

        /// Looks up a scene still on its level.
        ///
        /// @param level Zero-based Apt level, defaulting to the page.
        /// @return A borrowed scene, or null for an invalid level, an original movie or a scene already detached
        ///         or closed.
        PageScene* Shown(std::uint32_t level = PageLevel) const noexcept;

    private:
        /// Registration shared by the standard and widescreen movie.
        struct Entry
        {
            std::string Movie;                                  ///< Base name used for case-insensitive lookup.
            Factory Make;                                       ///< Optional producer invoked on each matching load.
            std::function<std::unique_ptr<PageScene>()> OnShow; ///< Deferred producer for initially hidden movies.
        };

        /// Last load on one Apt level, retained even if the scene closes itself.
        struct Level
        {
            std::string Movie;          ///< Loaded name without the widescreen suffix.
            PageScene* Shown = nullptr; ///< Non-owning scene identity to check against the stack before use.
            bool Deferred = false;      ///< This particular load accepted an on-show producer.
            bool Prepared = false;      ///< Whether the registry has already called Prepare for this load.
        };

        /// Stores a replacement using the same lookup for immediate and deferred factories.
        /// @param replacement New registration, effective on the next matching load.
        void Register(Entry replacement);

        /// Searches registrations by base name.
        ///
        /// @param movie Name to match ignoring ASCII case.
        /// @return Borrowed entry until the registry changes, or null for a missing or empty factory.
        const Entry* Find(std::string_view movie) const noexcept;
        /// Replaces the level's previous contents and publishes any new scene before pushing it.
        ///
        /// @param level Validated level index.
        /// @param movie Base name to retain.
        /// @param loaded Unmodified movie name in title memory.
        /// @return True to pass the empty movie to Apt, false to keep the original on bypass, missing factory or
        ///         declined load.
        bool Load(std::uint32_t level, std::string_view movie, GPointer<const char> loaded);
        /// Applies an explicit change to a level's visibility.
        /// @param index Movie level receiving the write.
        /// @param visible Whether to show the overlay.
        void SetVisible(std::uint32_t index, bool visible);

        /// Publishes the completed scene and transfers its ownership to the scene stack.
        ///
        /// @param level Current movie association.
        /// @param made Initial or nested page replacing that movie.
        void Show(Level& level, std::unique_ptr<PageScene> made);

        /// Announces a prepared page or a newly installed overlay.
        ///
        /// @param level Slot holding the scene for this visit.
        void Opened(Level& level);

        /// Prepares a newly loaded page once and dispatches input to every live level.
        ///
        /// @note BLACK's empty movie lacks PagePrepare, so the registry advances PageState to RunningPage itself.
        /// @param frontEnd State after input was read.
        void Update(black::FrontEnd& frontEnd);
        /// Releases the current page and delays the next load until its closing animation finishes.
        ///
        /// @note BLACK tests Leaving at 0x124487 and waits at PlayingOut.
        /// @param frontEnd State whose Leaving flag gates the transition.
        void Leave(black::FrontEnd& frontEnd);
        /// Removes closed scenes and finished transitions, retaining overlays when the front end stops.
        void FrameEnded();
        /// Detaches a level from its scene and either removes it or queues its closing animation.
        ///
        /// @param level Level whose current scene is being detached.
        /// @param letGo Whether to offer the scene a chance to play out.
        void TakeOff(Level& level, bool letGo = false);
        /// Removes a scene immediately if the stack still owns it.
        ///
        /// @param shown Possibly stale scene identity.
        void TakeOff(PageScene* shown);
        /// Checks membership without dereferencing a possibly stale pointer.
        ///
        /// @param shown Scene identity last recorded for a level or transition.
        /// @return True for a non-null scene still on the stack.
        bool IsAlive(const PageScene* shown) const noexcept;

        scene::SceneManager& scenes;          ///< Borrowed stack that owns each pushed scene.
        events::EventBus& events;             ///< Publication channel for pre-display changes by mods.
        std::vector<Entry> entries;           ///< Factories indexed by case-insensitive base name.
        std::array<Level, LevelCount> levels; ///< Current associations by Apt level number.
        /// Detached scenes to remove once they have played out.
        std::vector<PageScene*> leaving;
        /// Whether the registry is holding Leaving at PlayingOut.
        bool holdingLeave = false;
        bool bypassed = false; ///< Whether upcoming loads should skip all factories.
        /// Owns the instruction hooks and releases them before the state they use.
        hooks::OwnedHookGroup hooks;
    };

    /// Lets mods edit a replacement scene's nodes before the registry shows it.
    ///
    /// @note Published synchronously on the title's thread. Borrow the name and scene only for the callback.
    class PageSceneMade final : public events::EventOf<PageSceneMade>
    {
    public:
        static constexpr std::string_view Name = "foundry.page-scene.made"; ///< Event identifier used by subscribers.

        /// Borrows the load information for immediate publication.
        ///
        /// @param movie Base name in the front end's spelling.
        /// @param scene Newly created scene still owned by the loader.
        PageSceneMade(std::string_view movie, PageScene& scene) noexcept :
            Movie(movie),
            Scene(scene)
        {
        }

        /// Movie name as loaded, with _wide dropped and case preserved.
        const std::string_view Movie;
        PageScene& Scene; ///< Scene whose node tree subscribers may edit before display.
    };
}
