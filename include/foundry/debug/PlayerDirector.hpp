#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

namespace black
{
    struct Character;
}

namespace foundry::debug
{
    class CharacterPlacement;
    class FreeCamera;

    // The player in a mission, as the debug overlay changes them: invulnerable, with endless
    // ammunition, healed, or moved to the camera. On the title's thread.
    class FOUNDRY_API PlayerDirector
    {
    public:
        PlayerDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept;

        // The player's character, in a mission.
        static black::Character* GetPlayer() noexcept;

        // Each frame: keeps what is set.
        void Frame();

        bool IsInvulnerable() const noexcept
        {
            return invulnerable;
        }

        void SetInvulnerable(bool immune) noexcept
        {
            invulnerable = immune;
        }

        // The weapon in hand's rounds held at the most it has had.
        bool HasEndlessAmmo() const noexcept
        {
            return endlessAmmo;
        }

        void SetEndlessAmmo(bool endless) noexcept
        {
            endlessAmmo = endless;
        }

        // Back to the most health the player has had: false where there is no living player.
        bool Heal();
        // Where the camera is, its feet below it, which lands it: false where there is no
        // player or camera.
        bool MoveToCamera();

        float GetMostHealth() const noexcept
        {
            return mostHealth;
        }

    private:
        CharacterPlacement& placement;
        FreeCamera& camera;
        bool invulnerable = false;
        bool endlessAmmo = false;
        // Whether it set the player's invulnerability, which it clears once off.
        bool protecting = false;
        const black::Character* player = nullptr;
        float mostHealth = 0.f;
        // The weapon whose rounds it holds, and the most it has had.
        const void* weapon = nullptr;
        std::uint16_t mostRounds = 0;
    };
}
