#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <optional>

namespace foundry::ui::hud
{
    /// What the player's HUD can show, read once a frame for every panel.
    struct FOUNDRY_API HUDState
    {
        /// Number of Weapon while the player holds none.
        static constexpr std::int32_t NoWeapon = -1;

        float Health = 0.f;             ///< Share of the health bar, from zero to one, as BLACK's own bar shows it.
        unsigned Medkits = 0;           ///< Medkits carried.
        std::int32_t Weapon = NoWeapon; ///< Number of the weapon in hand, as WeaponInstance::ID.
        std::uint32_t AmmoKind = 0;     ///< Its kind of ammunition in arsenal::AmmoRegistry.
        unsigned Rounds = 0;            ///< Rounds in the weapon.
        unsigned MagazineSize = 0;      ///< Rounds it holds when full.
        unsigned Reserve = 0;           ///< Rounds carried for it.
        unsigned Grenades = 0;          ///< Hand grenades carried.
        bool Unlimited = false;         ///< Whether the reserve never runs out, as with silver weapons.
        bool Reloading = false;         ///< Whether the magazine is being changed.
        bool Loading = false;           ///< Whether rounds are being put in one after another.

        /// Reads the player of the level being played.
        ///
        /// @return Its state, or nothing outside a level.
        /// @note On the title's thread.
        static std::optional<HUDState> Read();
    };
}
