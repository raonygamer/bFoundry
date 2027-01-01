#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/MissionObjects.hpp>
#include <foundry/black/Streaming.hpp>
#include <foundry/script/detail/StageLease.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes::detail
{
    /// The two independent dispatch tables resulting from a handover.
    struct FOUNDRY_API ScriptTables
    {
        black::MissionObjects Regular; ///< Lists belonging to the unit taking over.
        black::MissionObjects Earlier; ///< Exact counts and pointers of the retiring stage.

        /// Preflights every pair without modifying the live registry.
        ///
        /// @param registry Original table at the start of deactivation.
        /// @param slot Unit leaving its native bank.
        /// @param arena Still valid allocator for this stage's lists.
        /// @return False if any list would be shared, lost or outside its storage.
        /// @note 0x1E20D5 through 0x1E23A3 take the first free side independently for
        ///       each object class. The timers and counters are reversed, and the
        ///       prop pair follows the effects even though its counts precede them.
        bool Split(const black::MissionObjects& registry, const black::UnitSlot& slot, const black::LevelArena& arena) noexcept;
    };

    /// One live script and its dispatcher after its original slot has been reused.
    class FOUNDRY_API UnitDispatch
    {
    public:
        /// @param hooks Group owning the title-side dispatch and final reset hooks.
        /// @return Whether all script traversals and cleanup sites were recognized.
        static bool Install(HookGroup& hooks);

        /// Transfers this exact script in lieu of its ordinary reset at 0x1EB28E.
        ///
        /// @param source Unit giving up its streaming slot.
        /// @param destination Address-stable copy within the mission.
        /// @param table Additional object table, initially empty.
        /// @note Units with spawn lists follow BLACK's original actor and script lifetime.
        /// @return True once both the script records and dispatched lists have moved.
        bool Take(black::UnitSlot& source, black::UnitSlot& destination, black::MissionObjects& table);

        /// Stops the script through the native cleanup path.
        ///
        /// @param slot Earlier unit removed from public traversal.
        /// @param table Its detached two-list registry.
        void Stop(black::UnitSlot& slot, black::MissionObjects& table);

        /// Retires the script editor after all world objects referencing it have left.
        void Release();

    private:
        script::detail::StageLease stage; ///< Owns any additional records installed by mods.
        GAllocation areas;                ///< Dispatch list excluding obsolete travel commands.
    };
}
