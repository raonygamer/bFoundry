#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace black
{
    struct Character;
}

namespace foundry::debug
{
    class CharacterPlacement;
    class FreeCamera;

    /// Applies the debug overlay's invulnerability, ammunition, healing and movement commands to the local
    /// player.
    ///
    /// @note Use on the title thread.
    class FOUNDRY_API PlayerDirector
    {
    public:
        /// Associates commands with the mission's placement and camera services.
        ///
        /// @param placer Placement service shared for the mission.
        /// @param freeCamera Camera controller borrowed for view and landing commands.
        PlayerDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept;

        /// Locates the local character in the active world.
        ///
        /// @return Borrowed character or null without a mission and a local player.
        static black::Character* GetPlayer() noexcept;

        /// Maintains the selected overrides and resets observations when the player changes.
        void Frame();

        /// Reads the debug override.
        ///
        /// @return Whether each frame requests immunity.
        bool IsInvulnerable() const noexcept
        {
            return invulnerable;
        }

        /// Changes the immunity request for subsequent frames.
        ///
        /// @param immune True to protect the player, false to clear protection applied here.
        void SetInvulnerable(bool immune) noexcept
        {
            invulnerable = immune;
        }

        /// Reads the ammunition override.
        ///
        /// @return True to hold the current primary mode at its highest observed round count.
        bool HasEndlessAmmo() const noexcept
        {
            return endlessAmmo;
        }

        /// Changes whether the current round count is replenished.
        ///
        /// @param endless True to retain the highest count while this mode is held.
        void SetEndlessAmmo(bool endless) noexcept
        {
            endlessAmmo = endless;
        }

        /// Restores the best observed health without reducing current health.
        ///
        /// @return False without a living local character.
        bool Heal();
        /// @param fraction Portion of maximum observed health, in (0,1].
        /// @return True for a live player with a known maximum.
        bool SetHealth(float fraction);
        /// @return True after saving the current position and direction in this unit.
        bool Mark();
        /// @return True if the mark is still in the loaded unit.
        bool HasMark() const noexcept;
        /// @return True after placing the player at the mark.
        bool Recall();
        /// @param feet World position.
        /// @param heading Horizontal angle in radians.
        /// @return True after the title has placed the player.
        bool Move(const std::array<float, 3>& feet, float heading);

        /// Lands and places the player one eye height below the camera.
        ///
        /// @return False without a player or view or if placement fails.
        bool MoveToCamera();

        /// Reads the health observed since the current player appeared.
        ///
        /// @return Highest sample or zero before a sample.
        float GetMostHealth() const noexcept
        {
            return mostHealth;
        }

    private:
        /// Local to one visit to a streamed unit.
        struct Marker
        {
            std::array<float, 3> Feet; ///< World position.
            float Heading;             ///< Horizontal angle in radians.
            std::uint8_t Level;        ///< Disc resource identity.
            int Unit;                  ///< Owning unit.
        };

        std::optional<Marker> marker;  ///< Snapshot invalidated on level or unit change.
        CharacterPlacement& placement; ///< Shared service for moving the player.
        FreeCamera& camera;            ///< Flight controller to land before placement.
        bool invulnerable = false;     ///< Whether the next update should set the game's immunity flag.
        bool endlessAmmo = false;      ///< Whether to retain ammunition in the current primary mode.
        /// Whether it set the player's invulnerability, which it clears once off.
        bool protecting = false;
        /// Latest player identity, used to discard observations across levels.
        const black::Character* player = nullptr;
        float mostHealth = 0.f; ///< Largest health observed for this player.
        /// Identity of the primary mode whose rounds are tracked.
        const void* weapon = nullptr;
        std::uint16_t mostRounds = 0; ///< Highest round count observed while tracking that mode.
    };
}
