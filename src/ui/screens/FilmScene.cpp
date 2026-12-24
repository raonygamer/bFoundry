#include <foundry/ui/screens/FilmScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/PageEvents.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>
#include <foundry/ui/screens/PressStartScene.hpp>

namespace foundry::ui::screens
{
    namespace
    {
        /// FECurrentFmv values from each movie's PagePrepare.
        /// @param page Role of the current movie.
        /// @return Film index, absent when StartVideo supplies it.
        std::optional<std::uint32_t> FilmFor(FilmPage page)
        {
            switch (page)
            {
            case FilmPage::Boot:
                return 1;
            case FilmPage::IntroCredits:
                return 6;
            case FilmPage::Introduction:
                return 4;
            case FilmPage::Credits:
                return 21;
            case FilmPage::Player:
                return {};
            }
            return {};
        }
    }

    void FilmScene::Install(FrontEndPageRegistry& pages)
    {
        if (!black::AptCallFunction)
        {
            return;
        }
        for (const auto& [name, kind] : { std::pair{ "BootSequence", FilmPage::Boot }, std::pair{ "IntroCredits", FilmPage::IntroCredits }, std::pair{ "BlackIntroSequence", FilmPage::Introduction }, std::pair{ "FMVPlayer", FilmPage::Player }, std::pair{ "Credits", FilmPage::Credits } })
        {
            pages.Replace(name, [kind](GPointer<const char>) -> std::unique_ptr<PageScene>
            {
                return std::unique_ptr<PageScene>(new FilmScene(kind));
            });
        }
    }

    FilmScene::FilmScene(FilmPage kind) :
        pageKind(kind)
    {
    }

    void FilmScene::Prepare(black::FrontEnd&)
    {
        auto& events = GetRuntime().GetEvents();
        signal = events.Subscribe<PageSignal>([this](const PageSignal& event)
        {
            if (event.Scene == this && event.Method == "FmvHasFinished")
            {
                finished = true;
            }
        });
        FilmPagePreparing event;
        event.Page = pageKind;
        event.Film = FilmFor(pageKind);
        events.Publish(event);
        auto* state = black::FrontEndState::Get();
        if (state && event.Film && *event.Film < black::FrontEnd::FilmCount)
        {
            state->Film = *event.Film;
            state->LoopFilm = 0;
        }
    }

    void FilmScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        if (!signal || handled || frontEnd.PageState != black::FrontEnd::RunningPage || frontEnd.CallPending || !frontEnd.GetRequested().empty())
        {
            return;
        }
        const bool confirm = frontEnd.Input == black::MenuInput::Confirm;
        if (!finished && !confirm)
        {
            return;
        }
        FilmPageAction event;
        event.Page = pageKind;
        event.Finished = finished;
        GetRuntime().GetEvents().Publish(event);
        if (event.Consumed || !frontEnd.GetRequested().empty() || frontEnd.CallPending)
        {
            handled = finished;
            return;
        }
        // The finale keeps FMVPlayer open while the credits scroll. A
        // background film ending advances its playlist at 0x1F8CCB. Only
        // finishing the scroll itself returns the team to the results.
        if (auto* state = black::FrontEndState::Get(); pageKind == FilmPage::Player && state && state->CreditsActive && !state->CreditsFinished)
        {
            if (confirm)
            {
                state->CreditsFinished = 1;
            }
            else if (Route(frontEnd, true))
            {
                finished = false;
            }
            return;
        }
        // A skip only requests playback shutdown. FmvHasFinished still owns the transition.
        handled = Route(frontEnd, finished) && finished;
    }

    bool FilmScene::Route(black::FrontEnd& frontEnd, bool complete) const
    {
        using options::NativeOption;
        switch (pageKind)
        {
        case FilmPage::Boot:
            return complete ? frontEnd.Open(PressStartScene::Movie) : NativeOption::Queue("DebugGoToTitleMenu");
        case FilmPage::IntroCredits:
            return complete ? frontEnd.Open("BlackIntroSequence") : NativeOption::Queue("SkipIntroCredits");
        case FilmPage::Introduction:
            return NativeOption::Queue(complete ? "StartMainMenu" : "StartMainMenuSkip");
        case FilmPage::Player:
            if (complete)
            {
                return NativeOption::Queue("TriggerFMVDone", 1);
            }
            // TriggerFMVDone(0) checks the replay flag at 0x112670. Ask
            // the active player to stop without changing mission progress.
            if (auto* state = black::FrontEndState::Get(); state && state->Films.State >= 2 && state->Films.State <= 0x1C)
            {
                state->Films.Skip = 1;
                return true;
            }
            return false;
        case FilmPage::Credits:
            // Only OptionsMenuXbox is on disc, including when the credits finish naturally.
            return frontEnd.Open(OptionsMenuScene::Movie);
        }
        return false;
    }
}
