#include <foundry/debug/MissionTools.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/ui/FrameEnd.hpp>

#include <algorithm>
#include <array>
#include <span>

#include <utility>

namespace foundry::debug
{
    namespace
    {
        /// Display name associated with a game level.
        ///
        /// @note Names follow Blackout Legacy's debug panel. BLACK's mission selector determines campaign order
        ///       through black::Mission.
        struct MissionEntry
        {
            std::uint8_t Level;    ///< Level ID, independent of its position in the campaign.
            std::string_view Name; ///< Mission caption for the debug panel.
        };

        /// Known campaign captions indexed by lookup of the level ID.
        constexpr std::array<MissionEntry, 8> MissionNames = { { { 0, "Veblensk City Streets" }, { 1, "Treneska Border Crossing" }, { 3, "Naszran Foundry" }, { 4, "Tivliz Asylum" }, { 5, "Naszran Town" }, { 6, "Vratska Dockyard" }, { 7, "Graznei Bridge" }, { 8, "Spetriniv Gulag" } } };

        static_assert(MissionNames.size() == black::Mission::Count);
    }

    std::uint8_t MissionTools::GetLevel(std::size_t index) noexcept
    {
        if (index >= MissionNames.size())
        {
            return UINT8_MAX;
        }
        const auto* order = black::Mission::Levels.Get();
        return order ? order[index] : MissionNames[index].Level;
    }

    std::string_view MissionTools::GetLevelName(std::uint8_t level) noexcept
    {
        const auto found = std::ranges::find(MissionNames, level, &MissionEntry::Level);
        return found != MissionNames.end() ? found->Name : std::string_view("?");
    }

    MissionTools::MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, foundry::host::Input* input, input::Controls* controls, std::function<bool()> held) :
        scene(placement, machine),
        units(placement, scene),
        camera(input, controls, std::move(held)),
        player(placement, camera),
        enemies(placement, camera),
        hooks(machine),
        physics(std::make_unique<PhysicsTrace>(machine)),
        scenario(*this, controls),
        weapons(levels.GetEquipment()),
        assets(levels.GetEquipment(), weapons, props.GetProps()),
        laterHooks(machine)
    {
        levels.Install(hooks);
        units.Install(hooks);
        camera.Install(hooks);
        enemies.Install(hooks);
        assets.Install(laterHooks);
        props.Install(laterHooks);
        weapons.Install(laterHooks);
        frameEnd.Add("mission tools", [this]
        {
            films.Frame();
            camera.Frame();
            player.Frame();
            scene.Frame();
            levels.Frame(scene);
            units.Frame();
            enemies.Frame();
            props.Frame();
            scenario.Frame();
        });
    }

    MissionStatus MissionTools::CheckMission(std::uint8_t level) const
    {
        const auto* const order = black::Mission::Levels.Get();
        const auto* const game = black::Game::Get();
        const auto* const frontEnd = black::FrontEnd::Get();
        if (!order || !game || !frontEnd || !frontEnd->Ready || !black::Input::Map)
        {
            return MissionStatus::Unavailable;
        }
        const auto* extra = levels.Find(level);
        if (extra && !levels.CanLoad(*extra))
            return MissionStatus::Unavailable;
        if (!std::ranges::contains(std::span(order, black::Mission::Count), extra ? extra->Resources : level))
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
            if (extra)
                return black::Mission::Restart ? MissionStatus::Ready : MissionStatus::Unavailable;
            return black::Mission::StartNew ? MissionStatus::Ready : MissionStatus::Unavailable;
        }
        if (!LevelRegistry::Ready())
        {
            return MissionStatus::Loading;
        }
        return black::Mission::Restart ? MissionStatus::Ready : MissionStatus::Unavailable;
    }

    MissionStatus MissionTools::StartMission(std::uint8_t level, int stage, bool film)
    {
        if (const MissionStatus status = CheckMission(level); status != MissionStatus::Ready)
        {
            return status;
        }
        black::Game& game = *black::Game::Get();
        scene.Clear();
        game.Level = levels.Prepare(level);
        game.Stage = 1;
        game.NewMission = 1;
        Logger::Info("debug: starting level {}", level);
        if (film && game.IsInFrontEnd() && !levels.Find(level))
        {
            black::Mission::StartNew(GPointer<const char>());
        }
        else
        {
            black::Mission::Restart(GPointer<const char>());
        }
        // Both entries select the first stage themselves.
        game.Stage = static_cast<std::uint8_t>(stage);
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
