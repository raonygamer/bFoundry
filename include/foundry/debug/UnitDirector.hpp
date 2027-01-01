#pragma once

#include <foundry/HookGroup.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/debug/CollisionScene.hpp>

namespace foundry::debug
{
    /// Controls the spare streaming buffer without replacing the live unit.
    class FOUNDRY_API UnitDirector
    {
    public:
        /// @param mover Player placement service.
        /// @param fixtures Temporary collision scene, cleared before stage changes.
        UnitDirector(CharacterPlacement& mover, CollisionScene& fixtures);
        /// @param hooks Owned by the mission tools, outlives the installed callbacks.
        void Install(HookGroup& hooks);
        /// Replays a deferred transition once the next unit becomes resident.
        void Frame();

        /// @param unit One-based unit to load or release in the spare buffer.
        /// @param load True for load, false for unload.
        /// @return True after submitting the request to the streaming system.
        bool Stream(int unit, bool load);
        /// @param unit Resident destination.
        /// @return True after placing the player at its stage spawn.
        bool Teleport(int unit);
        /// @param unit Destination in the current disc mission.
        /// @return True when a mission restart has been issued.
        bool Travel(int unit);

    private:
        /// @param world Caller requesting the next area.
        /// @return True if normal streaming may proceed.
        bool Restore(black::World& world);
        CharacterPlacement& placement;   ///< Shared character service.
        CollisionScene& scene;           ///< Owned by mission tools.
        bool installed = false;          ///< Both streaming entry points are available.
        black::World* changed = nullptr; ///< World with a manually selected spare.
        int deferred = 0;                ///< Script request waiting on the spare.
        int visiting = 0;                ///< Keep this stage resident until the player returns.
    };
}
