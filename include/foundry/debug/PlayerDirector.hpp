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
        PlayerDirector(CharacterPlacement& placement, FreeCamera& camera) noexcept;

        // The player's character, in a mission.
        static black::Character* player() noexcept;

        // Each frame: keeps what is set.
        void frame();

        bool invulnerable() const noexcept
        {
            return m_Invulnerable;
        }

        void setInvulnerable(bool invulnerable) noexcept
        {
            m_Invulnerable = invulnerable;
        }

        // The weapon in hand's rounds held at the most it has had.
        bool endlessAmmo() const noexcept
        {
            return m_EndlessAmmo;
        }

        void setEndlessAmmo(bool endless) noexcept
        {
            m_EndlessAmmo = endless;
        }

        // Back to the most health the player has had: false where there is no living player.
        bool heal();
        // Where the camera is, its feet below it, which lands it: false where there is no
        // player or camera.
        bool moveToCamera();

        float mostHealth() const noexcept
        {
            return m_MostHealth;
        }

    private:
        CharacterPlacement& m_Placement;
        FreeCamera& m_Camera;
        bool m_Invulnerable = false;
        bool m_EndlessAmmo = false;
        // Whether it set the player's invulnerability, which it clears once off.
        bool m_Protecting = false;
        const black::Character* m_Player = nullptr;
        float m_MostHealth = 0.f;
        // The weapon whose rounds it holds, and the most it has had.
        const void* m_Weapon = nullptr;
        std::uint16_t m_MostRounds = 0;
    };
}
