#include "GameFrames.hpp"
#include "ModManager.hpp"
#include "ui/animation/MovieClock.hpp"
#include "ui/menu/MoviePages.hpp"
#include <blackout/Context.hpp>
#include <blackout/RetailGameState.hpp>
#include <windows.h>

namespace mods
{
    namespace
    {
        struct FrontendUpdate
        {
            static constexpr unsigned Function = 0x124330;
            unsigned Return;
            blackout::GPointer<ui::MovieFrontend> Frontend;
        };
    }

    blackout::GuestFunction GameFrames::s_Update{};

    bool GameFrames::start(const blackout::ModAPI& api)
    {
        return api.registerHook(FrontendUpdate::Function, update, &s_Update);
    }

    void GameFrames::update(X86Context* cpu, std::uint8_t* base)
    {
        const auto game = *retail::Game::Current;
        const bool playing = game && *retail::World::Current && !game->inFrontend();
        tick(playing, GetForegroundWindow() == host().Window(), playing ? game->Level : -1);
        ui::MovieClock::instance().sample();
        const auto frontend = blackout::GPointer<FrontendUpdate>(cpu->esp)->Frontend;
        if (frontend && (!frontend->Ready || frontend->Page.Leaving))
            ui::MoviePages::dispatch(*cpu, frontend);
        s_Update(cpu, base);
    }
}
