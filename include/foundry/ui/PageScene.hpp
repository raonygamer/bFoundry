#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/ui/scene/Scene.hpp>

#include <memory>
#include <optional>

namespace foundry::ui
{
    /// Replaces a front end movie while preserving the game's page lifecycle.
    ///
    /// The page calls natives and sets front end variables directly. It receives the player's port and Start
    /// press through the front end, leaves stack input available below it and does not close automatically on
    /// Back. See docs/front-end-pages.md.
    ///
    /// @note The registry invokes page callbacks on the title's thread.
    class FOUNDRY_API PageScene : public scene::Scene
    {
    public:
        /// Receives the front end once after the page loads, in place of the movie's PagePrepare. Overlays such
        /// as the loading screen skip this step.
        virtual void Prepare(black::FrontEnd&)
        {
        }

        /// Receives the active front end on each update until release, after input is read and before the page
        /// runs.
        virtual void FrontEndUpdate(black::FrontEnd&)
        {
        }

        /// Offers a closing animation when the front end lets go of the page.
        ///
        /// @return True to stay visible until IsPlayedOut() succeeds, false for immediate removal.
        virtual bool Release()
        {
            return false;
        }

        /// Reports whether the front end can finish leaving.
        ///
        /// @return True once the closing animation is done, immediately by default.
        virtual bool IsPlayedOut() const
        {
            return true;
        }

        /// Queues a native child or parent on the same movie level after this page plays out.
        ///
        /// @param replacement Scene to prepare on the next visit to the level.
        /// @return False if the request is empty or a transition is already in progress.
        bool Follow(std::unique_ptr<PageScene> replacement);

    protected:
        /// Creates a nonmodal page that takes its commands through the front end.
        PageScene();

        /// A pointer gesture delivered once to the next front-end update of this page.
        struct Pointer
        {
            scene::Point Position; ///< Fitted canvas position.
            std::int32_t Wheel;    ///< Signed wheel notches.
            bool Clicked;          ///< Primary press edge.
        };

        /// Claims motion, clicks and wheel input remaining after overlays.
        ///
        /// @param input Current scene stack sample.
        void SamplePointer(scene::SceneInput& input);

        /// Retrieves the gesture awaiting dispatch on the title thread.
        ///
        /// @return Empty after consumption, on release or without new activity.
        std::optional<Pointer> TakePointer();

        /// Plays a front end sound if the game function is available.
        ///
        /// @param sound Cue to resolve against the active menu bank.
        static void Play(black::FrontEnd::Sound sound);

        /// Scales elapsed time at the configured menu speed.
        ///
        /// @note Check interface::MenuTiming::HasAnimations separately to decide whether to play.
        /// @param delta Elapsed seconds.
        /// @param boosted Apply the title opening boost to at most the first 50 milliseconds.
        /// @return Milliseconds to advance the movie clock.
        static float MovieMilliseconds(float delta, bool boosted = false);

    private:
        friend class FrontEndPageRegistry;

        std::optional<Pointer> pointer;       ///< Mouse input awaiting the next page tick.
        std::unique_ptr<PageScene> nextScene; ///< Discarded with this page if the game leaves the movie first.
        bool playingOut = false;              ///< Whether the next scene must wait for release.
    };
}
