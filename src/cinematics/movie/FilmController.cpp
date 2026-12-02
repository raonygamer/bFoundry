#include "FilmController.hpp"
#include "../settings/SettingsMenu.hpp"
#include "simulation/timing/FrameClock.hpp"
#include <blackout/Context.hpp>
#include <blackout/RetailGameState.hpp>

namespace cinematics
{
    namespace
    {
        const blackout::MovieCommands* s_Input{};

        struct FilmUpdate
        {
            static constexpr std::uint32_t Function = 0x209DC0, FrontendReturn = 0x20F0E6;
        };

        blackout::GuestFunction s_Update{};

        void tick(X86Context* cpu, std::uint8_t* base)
        {
            if (*blackout::GPointer<const unsigned>(cpu->esp) != FilmUpdate::FrontendReturn)
                return s_Update(cpu, base);
            const bool pressed = s_Input->skipPressed();
            const blackout::GPointer<retail::FilmFrontend> frontend(cpu->ebp);
            auto& player = frontend->Player;
            if (player.Movie && player.State >= 4 && player.State <= player.Playing)
            {
                player.Movie->FrameLength = simulation::FrameClock::retailSeconds();
                if (const auto game = *retail::Game::Current)
                    player.Movie->ClockStep = game->ClockStep;
            }
            if (pressed || SettingsMenu::skip(player.Name, sizeof(player.Name)))
                frontend->requestSkip();
            s_Update(cpu, base);
        }
    }

    bool FilmController::start(const blackout::ModAPI& api, const blackout::MovieCommands& input)
    {
        s_Input = &input;
        return blackout::bindGuestMemory(api) && api.registerHook(FilmUpdate::Function, tick, &s_Update);
    }
}
