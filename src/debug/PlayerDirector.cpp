#include <foundry/debug/PlayerDirector.hpp>

#include <foundry/black/Character.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/FreeCamera.hpp>

#include <algorithm>

namespace foundry::debug
{
    PlayerDirector::PlayerDirector(CharacterPlacement& placement, FreeCamera& camera) noexcept :
        m_Placement(placement),
        m_Camera(camera)
    {
    }

    black::Character* PlayerDirector::player() noexcept
    {
        const black::Game* const game = black::Game::current ? black::Game::get() : nullptr;
        black::World* const world = game && game->inMission() && black::World::current ? black::World::get() : nullptr;
        return world && world->Local.Type == black::Character::Player ? &world->Local : nullptr;
    }

    void PlayerDirector::frame()
    {
        black::Character* const character = player();
        if (character != m_Player)
        {
            // Another level's player: what it had is forgotten.
            m_Player = character;
            m_MostHealth = 0.f;
            m_Weapon = nullptr;
            m_Protecting = false;
        }
        if (!character)
        {
            return;
        }
        m_MostHealth = std::max(m_MostHealth, character->Health);
        if (m_Invulnerable)
        {
            character->Invulnerable = 1;
            m_Protecting = true;
        }
        else if (m_Protecting)
        {
            character->Invulnerable = 0;
            m_Protecting = false;
        }
        black::WeaponInstance* const weapon = character->Weapon.get();
        black::PrimaryFireMode* const primary = weapon ? weapon->Primary.get() : nullptr;
        if (!m_EndlessAmmo || !primary)
        {
            m_Weapon = nullptr;
            return;
        }
        if (m_Weapon != primary || primary->Rounds > m_MostRounds)
        {
            m_Weapon = primary;
            m_MostRounds = primary->Rounds;
        }
        else
        {
            primary->Rounds = m_MostRounds;
        }
    }

    bool PlayerDirector::heal()
    {
        black::Character* const character = player();
        if (!character || character->LifeState != black::Character::Alive)
        {
            return false;
        }
        character->Health = std::max(m_MostHealth, character->Health);
        return true;
    }

    bool PlayerDirector::moveToCamera()
    {
        black::Character* const character = player();
        const std::optional<CameraView> view = FreeCamera::view();
        if (!character || !view)
        {
            return false;
        }
        m_Camera.setFlying(false);
        return m_Placement.move(*character, { view->Position[0], view->Position[1] - EyeHeight, view->Position[2] }, view->heading());
    }
}
