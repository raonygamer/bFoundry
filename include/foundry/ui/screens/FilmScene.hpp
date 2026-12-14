#pragma once

#include <foundry/events/EventBus.hpp>
#include <foundry/ui/PageScene.hpp>

namespace foundry::ui
{
    class FrontEndPageRegistry;
}

namespace foundry::ui::screens
{
    /// Pages that delegate picture, sound and timing to BLACK's film player.
    enum class FilmPage
    {
        Boot,         ///< Platform and studio logos.
        IntroCredits, ///< Production credits before the introductory film.
        Introduction, ///< Introductory film.
        Player,       ///< Film selected by the current mission.
        Credits,      ///< Closing credits.
    };

    /// Published once before the game starts the requested film.
    struct FilmPagePreparing final : events::EventOf<FilmPagePreparing>
    {
        static constexpr std::string_view Name = "foundry.film-page.preparing"; ///< Event bus key.

        FilmPage Page = FilmPage::Player;  ///< Role in the front end.
        std::optional<std::uint32_t> Film; ///< Film table entry, empty to keep the game's selection.
    };

    /// A skip request or the game player's end notification, before dispatch.
    struct FilmPageAction final : events::EventOf<FilmPageAction>
    {
        static constexpr std::string_view Name = "foundry.film-page.action"; ///< Event bus key.

        FilmPage Page = FilmPage::Player; ///< Role in the front end.
        bool Finished = false;            ///< Natural completion, as opposed to a skip request.
        bool Consumed = false;            ///< Suppress the route. A consumer of completion supplies its own transition.
    };

    /// Film controls without a second player, film clock or drawing surface.
    class FOUNDRY_API FilmScene final : public PageScene
    {
    public:
        /// Registers the five film control movies.
        /// @param pages Active page registry.
        static void Install(FrontEndPageRegistry& pages);

        /// Selects a non-looping film unless the game already supplied it.
        /// @param frontEnd Active front end.
        void Prepare(black::FrontEnd& frontEnd) override;

        /// Processes one completion or skip through the game's front end.
        /// @param frontEnd Owner of input and navigation.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Binds this visit to a particular film route.
        /// @param kind Movie role.
        explicit FilmScene(FilmPage kind);

        /// Routes game completion separately from a player request to skip.
        /// @param frontEnd Navigation owner.
        /// @param complete Whether FmvHasFinished arrived.
        /// @return Whether the page or function request was accepted.
        bool Route(black::FrontEnd& frontEnd, bool complete) const;

        FilmPage pageKind;                     ///< Original control movie.
        bool finished = false;                 ///< The film player notified the current level.
        bool handled = false;                  ///< Completion has been dispatched once.
        events::EventBus::Subscription signal; ///< Lives only for this visit.
    };
}
