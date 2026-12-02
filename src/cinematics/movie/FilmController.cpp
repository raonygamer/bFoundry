#include "FilmController.hpp"
#include "../settings/SettingsMenu.hpp"
#include "simulation/timing/FrameClock.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>
#include <blackout/RetailFilmDefinition.hpp>
#include <blackout/RetailGameState.hpp>

namespace cinematics
{
    namespace
    {
        const blackout::MovieCommands* s_Input{};

        bool tick(X86Context& cpu)
        {
            const bool pressed = s_Input->skipPressed();
            const blackout::GPointer<retail::FilmFrontend> frontend(cpu.ebp);
            auto& player = frontend->Player;
            if (player.Movie && player.State >= 4 && player.State <= player.Playing)
            {
                player.Movie->FrameLength = simulation::FrameClock::retailSeconds();
                if (const auto game = *retail::Game::Current)
                    player.Movie->ClockStep = game->ClockStep;
            }
            if (player.State >= 2 && player.State <= player.Playing &&
                !retail::FilmDefinition::background(retail::FilmDefinition::Table.resolve(), frontend->FilmIndex) &&
                (pressed || SettingsMenu::skip(player.Name, sizeof(player.Name))))
                player.StopRequested = 1;
            return true;
        }
    }

    bool FilmController::start(const blackout::ModAPI& api, const blackout::MovieCommands& input)
    {
        s_Input = &input;
        static constexpr blackout::GuestProbe s_Tick{ tick };
        return s_Tick.publish(api, "SkipVideo");
    }
}
