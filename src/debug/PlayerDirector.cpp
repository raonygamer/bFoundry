#include <foundry/debug/PlayerDirector.hpp>

#include <cmath>
#include <foundry/black/Character.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/MissionTools.hpp>

#include <algorithm>

namespace foundry::debug
{
    PlayerDirector::PlayerDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept :
        placement(placer),
        camera(freeCamera)
    {
    }

    black::Character* PlayerDirector::GetPlayer() noexcept
    {
        const black::Game* const game = black::Game::Current ? black::Game::Get() : nullptr;
        black::World* const world = game && game->IsInMission() && black::World::Current ? black::World::Get() : nullptr;
        return world && world->Local.Type == black::Character::Player ? &world->Local : nullptr;
    }

    void PlayerDirector::Frame()
    {
        black::Character* const character = GetPlayer();
        if (marker && !HasMark())
            marker.reset();
        if (character != player)
        {
            // Another level's player: what it had is forgotten.
            player = character;
            mostHealth = 0.f;
            weapon = nullptr;
            protecting = false;
        }
        if (!character)
        {
            return;
        }
        mostHealth = std::max(mostHealth, character->Health);
        if (invulnerable)
        {
            character->Invulnerable = 1;
            protecting = true;
        }
        else if (protecting)
        {
            character->Invulnerable = 0;
            protecting = false;
        }
        black::WeaponInstance* const inHand = character->Carried.Weapon.Get();
        black::FireMode* const primary = inHand ? inHand->Primary.Get() : nullptr;
        if (!endlessAmmo || !primary)
        {
            weapon = nullptr;
            return;
        }
        if (weapon != primary || primary->Rounds > mostRounds)
        {
            weapon = primary;
            mostRounds = primary->Rounds;
        }
        else
        {
            primary->Rounds = mostRounds;
        }
    }

    bool PlayerDirector::Heal()
    {
        black::Character* const character = GetPlayer();
        if (!character || character->LifeState != black::Character::Alive)
        {
            return false;
        }
        character->Health = std::max(mostHealth, character->Health);
        return true;
    }

    bool PlayerDirector::SetHealth(float fraction)
    {
        auto* actor = GetPlayer();
        if (!actor || actor != player || actor->LifeState != black::Character::Alive || !(mostHealth > 0.f && fraction > 0.f && fraction <= 1.f))
            return false;
        actor->Health = std::max(1.f, mostHealth * fraction);
        return true;
    }

    bool PlayerDirector::Mark()
    {
        const auto* world = MissionTools::GetReadyWorld();
        const auto view = FreeCamera::GetView();
        if (!world || !view || !GetPlayer())
            return false;
        const auto& position = world->Local.Position;
        marker = Marker{ { position[0], position[1], position[2] }, view->GetHeading(), world->Level, world->Unit };
        return true;
    }

    bool PlayerDirector::HasMark() const noexcept
    {
        const auto* world = MissionTools::GetReadyWorld();
        return marker && world && marker->Level == world->Level && marker->Unit == world->Unit;
    }

    bool PlayerDirector::Recall()
    {
        return HasMark() && Move(marker->Feet, marker->Heading);
    }

    bool PlayerDirector::Move(const std::array<float, 3>& feet, float heading)
    {
        auto* actor = GetPlayer();
        if (!MissionTools::GetReadyWorld() || !actor || actor->LifeState != black::Character::Alive || !std::isfinite(heading) ||
            !std::ranges::all_of(feet, [](float v)
        {
            return std::isfinite(v) && std::abs(v) < 100000.f;
        }))
            return false;
        camera.SetFlying(false);
        return placement.Move(*actor, feet, heading);
    }

    bool PlayerDirector::MoveToCamera()
    {
        black::Character* const character = GetPlayer();
        const std::optional<CameraView> view = FreeCamera::GetView();
        if (!character || !view)
        {
            return false;
        }
        return Move({ view->Position[0], view->Position[1] - EyeHeight, view->Position[2] }, view->GetHeading());
    }
}
