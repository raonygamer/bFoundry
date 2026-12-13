#include <foundry/debug/PlayerDirector.hpp>

#include <foundry/black/Character.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/FreeCamera.hpp>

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
        black::WeaponInstance* const inHand = character->Weapon.Get();
        black::PrimaryFireMode* const primary = inHand ? inHand->Primary.Get() : nullptr;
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

    bool PlayerDirector::MoveToCamera()
    {
        black::Character* const character = GetPlayer();
        const std::optional<CameraView> view = FreeCamera::GetView();
        if (!character || !view)
        {
            return false;
        }
        camera.SetFlying(false);
        return placement.Move(*character, { view->Position[0], view->Position[1] - EyeHeight, view->Position[2] }, view->GetHeading());
    }
}
