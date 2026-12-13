#include <foundry/debug/MissionTools.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/ui/FrameEnd.hpp>

#include <algorithm>
#include <span>

#include <utility>

namespace foundry::debug
{
    MissionTools::MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, runner::Input* input, input::Controls* controls, std::function<bool()> held) :
        scene(placement),
        camera(input, controls, std::move(held)),
        player(placement, camera),
        enemies(placement, camera),
        hooks(machine),
        physics(std::make_unique<PhysicsTrace>(machine))
    {
        camera.Install(hooks);
        enemies.Install(hooks);
        frameEnd.Add("mission tools", [this]
        {
            films.Frame();
            camera.Frame();
            player.Frame();
            scene.Frame();
            enemies.Frame();
        });
    }

    MissionStatus MissionTools::CheckMission(std::uint8_t level) const
    {
        const auto* const levels = black::Mission::Levels.Get();
        const auto* const game = black::Game::Get();
        const auto* const frontEnd = black::FrontEnd::Get();
        if (!levels || !game || !frontEnd || !frontEnd->Ready || !black::Input::Map)
        {
            return MissionStatus::Unavailable;
        }
        if (!std::ranges::contains(std::span(levels, black::Mission::Count), level))
        {
            return MissionStatus::InvalidLevel;
        }
        if (*black::Input::Map == 0)
        {
            return MissionStatus::NoPlayer;
        }
        if (game->IsInFrontEnd())
        {
            if (frontEnd->PageState != black::FrontEnd::RunningPage || frontEnd->Requested == 1 || frontEnd->Leaving != 0)
            {
                return MissionStatus::ChangingPage;
            }
            return black::Mission::StartNew ? MissionStatus::Ready : MissionStatus::Unavailable;
        }
        if (!game->IsInMission())
        {
            return MissionStatus::Loading;
        }
        return black::Mission::Restart ? MissionStatus::Ready : MissionStatus::Unavailable;
    }

    MissionStatus MissionTools::StartMission(std::uint8_t level)
    {
        if (const MissionStatus status = CheckMission(level); status != MissionStatus::Ready)
        {
            return status;
        }
        black::Game& game = *black::Game::Get();
        scene.Clear();
        game.Level = level;
        game.Stage = 1;
        game.NewMission = 1;
        Logger::Info("debug: starting level {}", level);
        if (game.IsInFrontEnd())
        {
            black::Mission::StartNew(GPointer<const char>());
        }
        else
        {
            black::Mission::Restart(GPointer<const char>());
        }
        return MissionStatus::Ready;
    }

    bool MissionTools::SetDifficulty(std::uint32_t difficulty)
    {
        black::Game* const game = black::Game::Get();
        if (!game || difficulty > 3)
        {
            return false;
        }
        game->Difficulty = difficulty;
        return true;
    }
}
