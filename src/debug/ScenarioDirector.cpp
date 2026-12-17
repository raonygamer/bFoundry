#include <foundry/debug/ScenarioDirector.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/input/camera/CameraInput.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/screens/PressStartScene.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        using namespace std::chrono_literals;

        constexpr auto Limit = 90s; ///< Longest request, including a cold start and two loads.
        /// Time allowed for the view to follow a placement: the game holds the view for a while after a mission starts.
        constexpr auto PlaceTime = 30s;
        constexpr std::uint32_t PlaceEvery = 30; ///< Frames between placements while the view differs.
        constexpr std::uint32_t TurnAfter = 3;   ///< Frames a placement has to show before the view is turned.
        constexpr float Aligned = .01f;          ///< Largest accepted view error in radians.
        constexpr float Still = .0002f;          ///< Largest change of the view direction between frames once it has settled.
    }

    ScenarioDirector::ScenarioDirector(MissionTools& missionTools, input::Controls* inputControls) noexcept :
        tools(missionTools),
        controls(inputControls)
    {
    }

    bool ScenarioDirector::Begin(const Scenario& request)
    {
        if (!controls && (request.HideHUD || request.Pitch))
        {
            return false;
        }
        scenario = request;
        step = Step::FrontEnd;
        error = {};
        deadline = Clock::now() + Limit;
        frames = 0;
        travelled = false;
        tools.GetEnemies().SetSpawnsBlocked(scenario.RemoveEnemies);
        const auto* const world = LevelRegistry::Ready();
        if (world && !scenario.Restart && world->Level == scenario.Level && !tools.GetLevels().Find(scenario.Level))
        {
            step = Step::Loading;
        }
        Logger::Info("debug: scenario level {} unit {}", scenario.Level, scenario.Unit);
        return true;
    }

    void ScenarioDirector::Frame()
    {
        if (step == Step::Idle || step == Step::Ready || step == Step::Failed)
        {
            return;
        }
        if (Clock::now() > deadline)
        {
            Finish(Step::Failed, "timed out");
            return;
        }
        const Step current = step;
        switch (current)
        {
        case Step::FrontEnd:
            PassFrontEnd();
            break;
        case Step::Loading:
            AwaitStage();
            break;
        case Step::Placing:
            Place();
            break;
        default:
            break;
        }
        frames = step == current ? frames + 1 : 0;
    }

    void ScenarioDirector::PassFrontEnd()
    {
        const auto* const frontEnd = black::FrontEnd::Get();
        const auto* const game = black::Game::Get();
        if (!frontEnd || !game || !frontEnd->Ready || !black::Input::Map)
        {
            return;
        }
        if (game->IsInFrontEnd())
        {
            Hurry(true);
            tools.GetFilms().Skip();
            if (frontEnd->PageState != black::FrontEnd::RunningPage)
            {
                return;
            }
            if (*black::Input::Map == 0)
            {
                if (!black::FrontEnd::StartBootCheckProfile || !black::Input::AssignPlayer())
                {
                    Finish(Step::Failed, "player assignment unavailable");
                    return;
                }
                black::FrontEnd::StartBootCheckProfile(GPointer<const char>());
                return;
            }
            // The check copies the profile's settings just before it leaves for the credits.
            if (std::ranges::any_of(std::array<std::string_view, 3>{ "BootSequence", ui::screens::PressStartScene::Movie, "memcardmessage" }, [frontEnd](std::string_view page)
            {
                return black::FrontEnd::SamePage(frontEnd->GetPage(), page);
            }))
            {
                return;
            }
        }
        const MissionStatus status = tools.CheckMission(scenario.Level);
        if (status == MissionStatus::InvalidLevel)
        {
            Finish(Step::Failed, "invalid level");
            return;
        }
        if (status != MissionStatus::Ready)
        {
            return;
        }
        if (scenario.Difficulty && !tools.SetDifficulty(*scenario.Difficulty))
        {
            Finish(Step::Failed, "invalid difficulty");
            return;
        }
        if (tools.StartMission(scenario.Level, scenario.Unit, false) == MissionStatus::Ready)
        {
            step = Step::Loading;
        }
    }

    void ScenarioDirector::AwaitStage()
    {
        const auto* const world = LevelRegistry::Ready();
        if (!world)
        {
            return;
        }
        Hurry(false);
        if (scenario.Unit > world->Definition->UnitCount)
        {
            Finish(Step::Failed, "invalid unit");
            return;
        }
        if (world->Unit != scenario.Unit)
        {
            if (!travelled)
            {
                travelled = tools.GetUnits().Travel(scenario.Unit);
            }
            return;
        }
        if (PlayerDirector::GetPlayer() && FreeCamera::GetView())
        {
            step = Step::Placing;
        }
    }

    void ScenarioDirector::Place()
    {
        if (frames == 0)
        {
            placed = Clock::now();
            auto& enemies = tools.GetEnemies();
            if (scenario.RemoveEnemies)
            {
                // The game takes marked characters out at its next update.
                enemies.RemoveEnemies();
            }
            enemies.SetFrozenAll(scenario.FreezeEnemies);
            enemies.SetIgnoringPlayer(scenario.IgnorePlayer);
            tools.GetCamera().SetViewmodelHidden(scenario.HideViewmodel);
            auto& player = tools.GetPlayer();
            player.SetInvulnerable(scenario.Invulnerable);
            player.SetEndlessAmmo(scenario.EndlessAmmo);
            if (controls)
            {
                controls->GetPorts().SetHUDHidden(scenario.HideHUD);
            }
        }
        const auto view = FreeCamera::GetView();
        if (!view)
        {
            return;
        }
        const float turn = scenario.Feet ? std::remainder(scenario.Heading - view->GetHeading(), 2 * std::numbers::pi_v<float>) : 0.f;
        const bool turned = std::abs(turn) < Aligned;
        const bool tilted = !scenario.Pitch || std::abs(std::asin(std::clamp(view->Forward[1], -1.f, 1.f)) - *scenario.Pitch) < Aligned;
        const auto previous = std::exchange(facing, view->Forward);
        const bool still = std::ranges::equal(previous, facing, [](float before, float now)
        {
            return std::abs(before - now) < Still;
        });
        // The first frames still show the view from before the placement.
        if (frames > 1 && turned && tilted && still)
        {
            Finish(Step::Ready);
            return;
        }
        if (Clock::now() - placed >= PlaceTime)
        {
            Logger::Warn("debug: view heading {:.4f} pitch {:.4f}, requested {:.4f} {:.4f}, still {}", view->GetHeading(), std::asin(std::clamp(view->Forward[1], -1.f, 1.f)), scenario.Heading, scenario.Pitch.value_or(0.f), still);
            Finish(Step::Failed, "view did not settle");
            return;
        }
        if (frames % PlaceEvery == TurnAfter && !turned && controls)
        {
            // A placement turns the body. The view keeps its own heading.
            input::CameraInput::Turn(turn);
            return;
        }
        if (frames % PlaceEvery != 0)
        {
            return;
        }
        if (scenario.Feet && !tools.GetPlayer().Move(*scenario.Feet, scenario.Heading))
        {
            return;
        }
        if (scenario.Pitch)
        {
            input::CameraInput::SetPitch(*scenario.Pitch);
        }
    }

    void ScenarioDirector::Finish(Step outcome, std::string_view reason)
    {
        Hurry(false);
        step = outcome;
        error = reason;
        if (outcome == Step::Failed)
        {
            Logger::Warn("debug: scenario failed: {}", reason);
        }
        else
        {
            Logger::Info("debug: scenario ready");
        }
    }

    void ScenarioDirector::Hurry(bool fast) noexcept
    {
        if (hurried == fast)
        {
            return;
        }
        hurried = fast;
        if (fast)
        {
            animated = interface::MenuTiming::HasAnimations();
        }
        interface::MenuTiming::SetAnimations(!fast && animated);
    }
}
