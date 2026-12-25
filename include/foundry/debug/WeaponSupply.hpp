#pragma once

#include <foundry/debug/WeaponSounds.hpp>

#include <cstdint>
#include <map>
#include <shared_mutex>

namespace foundry::debug
{
    class Equipment;

    /// Makes the weapons of other levels usable in this one, by the player and by everyone else.
    ///
    /// A level has the models and gunshots of its own enemies' weapons alone. This answers the game's searches for the
    /// others' with what it has taken from a level that has them. The player's own view of a weapon is a stream, which
    /// Equipment leads to a level with it.
    class FOUNDRY_API WeaponSupply
    {
    public:
        /// @param loader Reads the models, and outlives this.
        explicit WeaponSupply(Equipment& loader) noexcept;

        /// Answers the game's searches for models and gunshots.
        ///
        /// @param hooks Registrations to remove before destroying this.
        void Install(HookGroup& hooks);

        /// Makes a weapon usable in any level, from now until the title shuts down: its model in hand and on the ground,
        /// and its gunshots.
        ///
        /// @param weapon The weapon's ResourceKey, its name in the WeaponDatabase.
        /// @return Whether the running level has all of it, or this does.
        /// @note Called on the title's thread, once the level's own files are in memory. Reads the disc the first time,
        ///       so that a unit's start is the place for it.
        bool Require(std::uint64_t weapon);

        /// @param voice Definition chosen by BLACK for a positional gunshot.
        /// @return Weapon key even when the voice came from another level or a related weapon.
        std::uint64_t GetWeapon(GPointer<const black::GunVoice> voice) const
        {
            return sounds.GetWeapon(voice);
        }

    private:
        Equipment& equipment;                           ///< Reads the models.
        WeaponSounds sounds;                            ///< The gunshots.
        mutable std::shared_mutex guard;                ///< Keeps the game's searches from what Require adds.
        std::map<std::uint64_t, GPointer<void>> models; ///< The models it answers with, by ResourceKey.
        bool installed = false;                         ///< Whether the searches are answered.
    };
}
