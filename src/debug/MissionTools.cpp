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

    black::World* MissionTools::GetReadyWorld() noexcept
    {
        const auto* game = black::Game::Current ? black::Game::Get() : nullptr;
        auto* world = black::World::Current ? black::World::Get() : nullptr;
        if (!game || !game->IsInMission() || game->Next || !world || world->LoadState != black::UnitSlot::Ready ||
            !world->Definition || world->Level != game->Level || world->Definition->Level != world->Level ||
            world->Unit < 1 || world->Unit > world->Definition->UnitCount)
            return nullptr;
        const auto& slot = world->Slots[world->GetSlot()];
        return slot.Stage && slot.Resident == world->Unit && slot.State == black::UnitSlot::Ready && slot.IsSettled() ? world : nullptr;
    }

    MissionTools::MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, foundry::host::Input* input, input::Controls* controls, std::function<bool()> held) :
        scene(placement, machine),
        units(placement, scene),
        camera(input, controls, std::move(held)),
        player(placement, camera),
        enemies(placement, camera),
        hooks(machine),
        physics(std::make_unique<PhysicsTrace>(machine)),
        scenario(*this, controls)
    {
        units.Install(hooks);
        camera.Install(hooks);
        enemies.Install(hooks);
        frameEnd.Add("mission tools", [this]
        {
            films.Frame();
            camera.Frame();
            player.Frame();
            scene.Frame();
            units.Frame();
            enemies.Frame();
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
        if (!std::ranges::contains(std::span(order, black::Mission::Count), level))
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
        if (!GetReadyWorld())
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
        game.Level = level;
        game.Stage = 1;
        game.NewMission = 1;
        Logger::Info("debug: starting level {}", level);
        if (film && game.IsInFrontEnd())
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
