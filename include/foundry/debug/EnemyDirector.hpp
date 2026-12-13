#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>

namespace black
{
    struct AIBrain;
    struct Character;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::debug
{
    class CharacterPlacement;
    class FreeCamera;

    // The characters the AI runs in a mission, the squad's and the enemies', as the debug
    // overlay commands them: frozen, made to go after a target, carried in front of the
    // camera, brought to it or visited, healed, armed with another weapon or taken out. Each
    // is named by its brain's index, and what is set for one is forgotten once another
    // character takes its brain. On the title's thread, but for its hooks, which run where
    // the AI thinks.
    class FOUNDRY_API EnemyDirector
    {
    public:
        static constexpr std::size_t BrainCount = 16;
        // A target: the player, none (its own choice), or a brain's index.
        static constexpr std::int32_t PlayerTarget = -2;
        static constexpr std::int32_t NoTarget = -1;
        // A brain's target that is neither: a point the level's scripts mark.
        static constexpr std::int32_t PointTarget = -3;

        EnemyDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept;

        // Hooks the brains' thinking and their targets' scoring: false where either is not
        // found, which leaves freezing and targets out.
        bool Install(HookGroup& hooks);

        // Each frame: forgets what was set for characters gone, keeps the targets set in
        // their brains' memory, and carries.
        void Frame();

        // The brain at index, while it runs a character in a mission.
        static black::AIBrain* Brain(std::uint32_t index) noexcept;
        // Its character's name: the squad's by theirs, the enemies' by their kind.
        static std::string_view CharacterName(std::uint32_t type) noexcept;
        // How it fires now.
        static std::string_view Firing(const black::AIBrain& brain) noexcept;
        // Its target now: PlayerTarget, a brain's index, PointTarget or NoTarget.
        static std::int32_t Target(const black::AIBrain& brain) noexcept;

        bool IsAllFrozen() const noexcept
        {
            return freezeAll.load(std::memory_order_relaxed);
        }

        void SetFrozenAll(bool freeze) noexcept
        {
            freezeAll.store(freeze, std::memory_order_relaxed);
        }

        // Whether the enemies leave the player alone, unless a target set says otherwise.
        bool IsIgnoringPlayer() const noexcept
        {
            return ignorePlayer.load(std::memory_order_relaxed);
        }

        void SetIgnoringPlayer(bool ignoring) noexcept
        {
            ignorePlayer.store(ignoring, std::memory_order_relaxed);
        }

        // Takes every enemy out, the squad left: how many.
        std::uint32_t RemoveEnemies();

        bool IsFrozen(std::uint32_t index) const noexcept;
        bool SetFrozen(std::uint32_t index, bool freeze);
        // The target set for it: PlayerTarget, NoTarget or a brain's index.
        std::int32_t ForcedTarget(std::uint32_t index) const noexcept;
        // Makes it go after other, for as long as other lives; false where other is gone or
        // its brain did not take it.
        bool SetTarget(std::uint32_t index, std::int32_t other);
        // Six metres ahead of the camera, facing it.
        bool Bring(std::uint32_t index);
        // Moves the player four metres short of it, looking as the camera does.
        bool Visit(std::uint32_t index);
        bool Heal(std::uint32_t index);
        bool Remove(std::uint32_t index);
        // Makes its weapon the one numbered weapon, as the game's own swap does: false where
        // the level has not loaded that weapon's model, which leaves it as it was.
        bool Arm(std::uint32_t index, std::uint32_t weapon);

        // The brain carried in front of the camera each frame, or none.
        std::optional<std::uint32_t> GetCarried() const noexcept
        {
            return carried;
        }

        bool SetCarried(std::optional<std::uint32_t> index);

    private:
        black::Character* Victim(std::uint32_t attacker, std::int32_t other) const noexcept;
        // Adds the victim to the brain's targets, which its group would refuse.
        static bool Remember(black::AIBrain& brain, black::Character& victim);
        void Forget(std::uint32_t index) noexcept;

        CharacterPlacement& placement;
        FreeCamera& camera;
        std::atomic<bool> freezeAll = false;
        std::atomic<bool> ignorePlayer = false;
        // A bit for each brain.
        std::atomic<std::uint32_t> frozen = 0;
        // The target IDs the scoring favours, by brain.
        std::array<std::atomic<std::int32_t>, BrainCount> forcedID;
        // What was set, as PlayerTarget, NoTarget or an index.
        std::array<std::int32_t, BrainCount> forced;
        // The character each brain ran when last seen.
        std::array<const black::Character*, BrainCount> bodies = {};
        std::optional<std::uint32_t> carried;
    };
}
