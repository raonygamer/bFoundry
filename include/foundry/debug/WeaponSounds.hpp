#pragma once

#include <foundry/HookGroup.hpp>
#include <foundry/black/Sound.hpp>

#include <cstddef>
#include <map>
#include <shared_mutex>
#include <span>
#include <vector>

namespace foundry::debug
{
    /// The gunshots of weapons a level does not carry, as others fire them.
    ///
    /// A level knows the sounds of its own enemies' weapons alone and leaves any other weapon silent. Asked for a
    /// weapon's, this takes its voices and samples from a level that has them and answers the game's searches with them
    /// where the running level's fail.
    ///
    /// @note Require runs on the title's thread; the searches on any of the title's threads.
    class FOUNDRY_API WeaponSounds
    {
    public:
        /// Answers the game's searches for voices and samples.
        ///
        /// @param hooks Registrations to remove before destroying this.
        /// @return False on a release without the searches, where no weapon gains sounds.
        bool Install(HookGroup& hooks);

        /// Makes a weapon's gunshots playable in any level, from now until the title shuts down.
        ///
        /// @param weapon The weapon's ResourceKey.
        /// @return Whether the running level has its sounds or this does.
        bool Require(std::uint64_t weapon);

        /// @param voice Sound definition assigned to an AI or teammate weapon.
        /// @return The equipped weapon key for a level or imported voice, or zero if unknown.
        std::uint64_t GetWeapon(GPointer<const black::GunVoice> voice) const;

    private:
        /// A weapon's voices, kept in title memory.
        struct Arsenal
        {
            std::vector<GPointer<black::GunVoice>> Common; ///< Anyone's.
            std::vector<GPointer<black::GunVoice>> Squad;  ///< The squad's own, by GunVoice::Speaker.
        };

        /// @param weapon The weapon's ResourceKey.
        /// @param type Character type of the shooter.
        /// @param shooter The shooter's number, which spreads the shooters over the voices.
        /// @return The voice to answer with, or null for a weapon not required.
        GPointer<black::GunVoice> Voice(std::uint64_t weapon, std::int32_t type, std::int32_t shooter) const;

        /// @param key A sample's ResourceKey.
        /// @return The sample to answer with, or null for one not loaded.
        GPointer<black::SoundSample> Sample(std::uint64_t key) const;

        /// Copies a weapon's voices from a level's data.
        ///
        /// @param level The level's StLevel.bin.
        /// @param weapon The weapon's ResourceKey.
        /// @param arsenal Receives the voices.
        /// @return Whether the level has the weapon and its entry is sound.
        static bool Copy(std::span<const std::byte> level, std::uint64_t weapon, Arsenal& arsenal);

        /// Makes the samples some voices play from a level's sound bank, those not made before.
        ///
        /// @param bank The level's AIWpns.awd.
        /// @param arsenal The voices.
        /// @return Whether every sample they name is ready.
        bool Load(std::span<const std::byte> bank, const Arsenal& arsenal);

        /// @param arsenal Receives a positional M203 voice using the player's own launch recording.
        /// @return Whether the disc supplied both launcher tuning and a playable sample.
        bool LoadLauncher(Arsenal& arsenal);

        mutable std::shared_mutex guard;                               ///< Keeps the searches from what Require adds.
        std::map<std::uint64_t, Arsenal> arsenals;                     ///< Voices by weapon.
        std::map<std::uint64_t, GPointer<black::SoundSample>> samples; ///< Samples by name, never released.
        bool installed = false;                                        ///< Whether the searches are answered.
    };
}
