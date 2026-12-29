#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace black
{
    struct AIBrain;
    struct Character;
    struct UnitSlot;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::debug
{
    class CharacterPlacement;
    class FreeCamera;

    /// A standalone enemy definition from the current mission.
    struct EnemySpawn
    {
        std::uint32_t Source; ///< Mission slot, valid only for this level.
        std::uint32_t Type;   ///< Character type for EnemyDirector::CharacterName.
    };

    /// Controls mission characters by AI brain index for the debug overlay. Each slot forgets its commands when
    /// its character changes.
    ///
    /// @note Issue commands on the title thread. Thinking and scoring hooks read the shared overrides where BLACK
    ///       runs its AI.
    class FOUNDRY_API EnemyDirector
    {
    public:
        static constexpr std::size_t BrainCount = 16; ///< Number of slots in the game's AI manager.
        /// Selection identifying the local player.
        static constexpr std::int32_t PlayerTarget = -2;
        static constexpr std::int32_t NoTarget = -1; ///< Leaves target selection to the game.
        /// A brain's target that is neither: a point the level's scripts mark.
        static constexpr std::int32_t PointTarget = -3;

        /// Connects character commands to placement and camera control.
        ///
        /// @param placer Placement service shared for the mission.
        /// @param freeCamera Camera controller borrowed for view and landing commands.
        EnemyDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept;

        /// Hooks AI updates and target scoring.
        ///
        /// @param hooks Registrations to remove before destroying this director.
        /// @return False if the manager or either function is unavailable, disabling freeze and target overrides.
        bool Install(HookGroup& hooks);

        /// Forgets commands for departed characters, refreshes forced targets and moves the carried character.
        void Frame();

        /// Release global and per-actor debug overrides on the title thread.
        void ClearOverrides() noexcept;

        /// Lists independent enemy creation points in mission order.
        ///
        /// @return Empty outside play or without the required title symbols.
        static std::vector<EnemySpawn> GetSpawns();

        /// Creates an enemy facing the camera, six metres ahead of the player or free camera.
        ///
        /// @param source Mission slot returned by GetSpawns.
        /// @return Assigned brain slot or no value if unavailable, full or placement failed.
        std::optional<std::uint32_t> Spawn(std::uint32_t source);

        /// Creates a character from a mission record without activating its script.
        ///
        /// @param source Mission slot returned by GetSpawns.
        /// @param feet World-space position.
        /// @param heading Facing in radians.
        /// @return Assigned brain slot or no value on rejection. A failed placement schedules removal.
        std::optional<std::uint32_t> SpawnAt(std::uint32_t source, const std::array<float, 3>& feet, float heading);

        /// Places an active AI through the title's character positioning routine.
        ///
        /// @param index Brain slot.
        /// @param feet World-space position.
        /// @param heading Facing in radians.
        /// @return False on an invalid slot, non-finite transform or placement failure.
        bool Move(std::uint32_t index, const std::array<float, 3>& feet, float heading);

        /// Tells whether a unit can have characters of a type: whether the level's file or the unit's own has their body.
        /// The game makes others of whatever body it last had, or fails.
        ///
        /// @param slot The unit's slot.
        /// @param type Character type, as GetSpawns gives them.
        /// @return False too while the unit is not in memory.
        static bool HasBody(const black::UnitSlot& slot, std::uint32_t type);

        /// Looks up a character's active AI state.
        ///
        /// @param index Zero-based brain slot.
        /// @return Borrowed brain or null outside a mission, for a bad slot or when idle.
        static black::AIBrain* Brain(std::uint32_t index) noexcept;
        /// Resolves a target without granting control over a mod-owned controller.
        ///
        /// @param index Controller number in the current level.
        /// @return Active brain from the living list or null if its owner has left.
        static const black::AIBrain* TargetBrain(std::uint32_t index) noexcept;
        /// Maps squad types to names and enemy types to roles.
        ///
        /// @param type Character type from the game's AI data.
        /// @return Static label or Character for an unknown type.
        static std::string_view CharacterName(std::uint32_t type) noexcept;
        /// Describes the current simulated firing state.
        ///
        /// @param brain Active AI state to inspect.
        /// @return Static label for the debug overlay.
        static std::string_view Firing(const black::AIBrain& brain) noexcept;
        /// Identifies the current target in the game's records.
        ///
        /// @param brain Active AI state to inspect.
        /// @return Brain index, PlayerTarget, PointTarget or NoTarget.
        static std::int32_t Target(const black::AIBrain& brain) noexcept;

        /// Checks the global override independently of individual slots.
        ///
        /// @return True when thinking is suspended for all active characters.
        bool IsAllFrozen() const noexcept
        {
            return freezeAll.load(std::memory_order_relaxed);
        }

        /// Changes the global override without clearing individual choices.
        ///
        /// @param freeze Whether to suspend thinking for living characters.
        void SetFrozenAll(bool freeze) noexcept
        {
            freezeAll.store(freeze, std::memory_order_relaxed);
        }

        /// Reads the global player scoring policy.
        ///
        /// @return True when scoring should ignore the player except as a forced target.
        bool IsIgnoringPlayer() const noexcept
        {
            return ignorePlayer.load(std::memory_order_relaxed);
        }

        /// Changes the player's score for unforced target selection.
        ///
        /// @param ignoring Whether to assign the game's no-target score.
        void SetIgnoringPlayer(bool ignoring) noexcept
        {
            ignorePlayer.store(ignoring, std::memory_order_relaxed);
        }

        /// Reads the policy for the mission's own enemies.
        ///
        /// @return True while its spawn points create none.
        bool AreSpawnsBlocked() const noexcept
        {
            return spawnsBlocked.load(std::memory_order_relaxed);
        }

        /// Lets the mission create enemies or refuses them, as when the game has no slot left.
        ///
        /// @note The squad and Spawn are unaffected. A refused point asks again later.
        /// @param blocked Whether to refuse.
        void SetSpawnsBlocked(bool blocked) noexcept
        {
            spawnsBlocked.store(blocked, std::memory_order_relaxed);
        }

        /// Requests removal of active enemies while keeping the squad.
        ///
        /// @return Number marked for removal.
        std::uint32_t RemoveEnemies();

        /// Tests the slot's own freeze bit.
        ///
        /// @param index Zero-based brain slot.
        /// @return False for an unset bit or invalid index, regardless of global freeze.
        bool IsFrozen(std::uint32_t index) const noexcept;
        /// Changes one slot's thinking override.
        ///
        /// @param index Brain slot.
        /// @param freeze Whether to suspend its normal update.
        /// @return False without a running brain.
        bool SetFrozen(std::uint32_t index, bool freeze);
        /// Reads the requested target independently of the game's selection.
        ///
        /// @param index Zero-based brain slot.
        /// @return Brain index, PlayerTarget or NoTarget for an unset or invalid slot.
        std::int32_t ForcedTarget(std::uint32_t index) const noexcept;
        /// Replaces a forced target or restores normal selection. A valid override remains for the next frame to
        /// retry if the brain initially refuses it.
        ///
        /// @param index Zero-based brain slot.
        /// @param other PlayerTarget, another brain index or NoTarget to clear.
        /// @return False without a running brain, valid target or accepted memory update.
        bool SetTarget(std::uint32_t index, std::int32_t other);
        /// Places the character six metres ahead facing the camera.
        ///
        /// @param index Zero-based brain slot.
        /// @return False without the required view or characters or when placement fails.
        bool Bring(std::uint32_t index);
        /// Lands and places the player four metres short of the character along the camera heading.
        ///
        /// @param index Zero-based brain slot.
        /// @return False without a player, character or view or when placement fails.
        bool Visit(std::uint32_t index);
        /// Restores the game's starting health.
        ///
        /// @param index Zero-based brain slot.
        /// @return False for a missing or nonliving character.
        bool Heal(std::uint32_t index);
        /// Marks a character for the game's removal update.
        ///
        /// @param index Zero-based brain slot.
        /// @return False if the slot is inactive.
        bool Remove(std::uint32_t index);
        /// Requests a different equipment model for the simulated character.
        ///
        /// @note BLACK's swap at 0x1E88B9 changes the attachment first. If the level lacks the model, the
        ///       instance is left intact.
        /// @param index Zero-based brain slot.
        /// @param weapon ID in the game's equipment database.
        /// @return False for missing character data, swap routines or model.
        bool Arm(std::uint32_t index, std::uint32_t weapon);

        /// Checks which character follows the camera.
        ///
        /// @return The carried slot or no value.
        std::optional<std::uint32_t> GetCarried() const noexcept
        {
            return carried;
        }

        /// Selects a character to follow the camera each frame.
        ///
        /// @param index New brain slot or no value to release the current one.
        /// @return False for an inactive slot.
        bool SetCarried(std::optional<std::uint32_t> index);

    private:
        /// Resolves a target selection to an addressable character.
        ///
        /// @param attacker Slot making the selection.
        /// @param other PlayerTarget or another brain index.
        /// @return Borrowed character or null for a missing, self or invalid target.
        black::Character* Victim(std::uint32_t attacker, std::int32_t other) const noexcept;
        /// Requests a target record, temporarily separating members of the same group.
        ///
        /// @note BLACK's AIBrain::Remember rejects targets in the brain's own group.
        /// @param brain Active brain with a body.
        /// @param victim Character whose group is restored after the call.
        /// @return False if the routine is unavailable or rejects the update.
        static bool Remember(black::AIBrain& brain, black::Character& victim);
        /// Clears a slot's freeze, forced target and carry selection.
        ///
        /// @param index Valid slot whose previous occupant is gone.
        void Forget(std::uint32_t index) noexcept;

        CharacterPlacement& placement;           ///< Shared service for character moves.
        FreeCamera& camera;                      ///< Controller to land when moving the player.
        std::atomic<bool> freezeAll = false;     ///< Global override consulted by the thinking hook.
        std::atomic<bool> ignorePlayer = false;  ///< Whether scoring should suppress ordinary player targets.
        std::atomic<bool> spawnsBlocked = false; ///< Whether the mission's enemies are refused.
        std::atomic<bool> summoning = false;     ///< Whether the current creation is SpawnAt's.
        /// Per-slot freeze bits read by the thinking hook.
        std::atomic<std::uint32_t> frozen = 0;
        /// The target IDs the scoring favours, by brain.
        std::array<std::atomic<std::int32_t>, BrainCount> forcedID;
        /// What was set, as PlayerTarget, NoTarget or an index.
        std::array<std::int32_t, BrainCount> forced;
        /// The character each brain ran when last seen.
        std::array<const black::Character*, BrainCount> bodies = {};
        std::optional<std::uint32_t> carried; ///< Slot following the view, empty when none is carried.
    };
}
