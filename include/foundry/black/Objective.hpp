#pragma once

#include <foundry/black/ScriptObject.hpp>

/// @file
/// BLACK's mission objectives and the scripts that advance them (USA default.xbe).

namespace black
{
    /// @note 0x1BA710 searches by both halves of the key. 0x1BA430 tests the count and category.
    struct ObjectiveDefinition
    {
        std::array<std::uint32_t, 2> Key; ///< Identifier in the mission file.
        Padding<0x14 - 8> Unknown8;       ///< Display metadata.
        std::uint8_t Target;              ///< Progress needed for completion.
        std::uint8_t Flags;               ///< Category bits, including the secondary objectives at 0x3C.

        /// @return Identifier shared by the objective's actions.
        std::uint64_t ID() const noexcept
        {
            return (static_cast<std::uint64_t>(Key[1]) << 32) | Key[0];
        }
    };

    /// @note The search at 0x1BA710 walks the world's table in steps of twelve bytes.
    struct Objective
    {
        GPointer<ObjectiveDefinition> Definition; ///< Static objective data.
        std::uint32_t Progress;                   ///< Current count.
        std::uint32_t State;                      ///< Inactive, active, in progress or complete.

        /// Advances the row in ESI with the action's message in EAX (0x1BA430).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Objective>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Advance;
    };

    /// @note 0x1C2290 dispatches on Mode and passes the key and message to 0x1BA710.
    struct ObjectiveActionData
    {
        std::array<std::uint32_t, 2> Key; ///< Objective to change.
        std::uint32_t Message;            ///< Script message supplied on advancement.
        std::uint8_t Mode;                ///< Zero activates the objective, one advances it.

        /// @return Identifier of the objective changed by the action.
        std::uint64_t ID() const noexcept
        {
            return (static_cast<std::uint64_t>(Key[1]) << 32) | Key[0];
        }
    };

    /// A scripted objective change. Several different actions can advance the same row.
    struct ObjectiveAction
    {
        ScriptObject Object;                ///< Links and unique action key.
        Padding<8> Unknown18;               ///< Script metadata.
        GPointer<ObjectiveActionData> Data; ///< Parameters read at 0x1C2290.

        /// The action's Trigger virtual, with the instigator on the stack.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ObjectiveAction>>, GPointer<void>)>::Resolved Trigger;
    };

    /// Counters used by the current mission's score and debriefing.
    ///
    /// @note USA 0x1BA54D and 0x1F1FD7 update the mission totals. RecordKill updates the signed streak at
    ///       0x1FF6A7 and increments one of two kill counts at 0x1FF738 or 0x1F5D22. The head hit at
    ///       0x1E78F9 sets flag 0x20, counted separately at 0x1F5D5E and saved at 0x1FC6CF.
    struct MissionStatistics
    {
        /// Indices of completed objectives in Counts.
        ///
        /// @note USA 0x1F1FD4 dispatches the definition's category bits. At 0x1F5BD3 the target calculation
        ///       counts Recon and Armament at most once each, then each Blackmail and Intel objective.
        enum Count : std::size_t
        {
            Primary = 1, ///< Mandatory mission goals.
            Destruction, ///< Destruction targets.
            Blackmail,   ///< Blackmail documents destroyed.
            Intel,       ///< Intelligence collected.
            Recon,       ///< Reconnaissance about the next mission.
            Armament,    ///< Hidden weapon found.
        };

        Padding<0x12> Unknown0;             ///< Preceding statistics.
        std::int16_t BestStreak;            ///< Longest streak recorded once the chain exceeds three kills.
        std::array<std::uint8_t, 8> Counts; ///< Current mission totals.
        std::uint16_t OrdinaryKills;        ///< Kills without a scoring flag.
        std::uint16_t SpecialKills;         ///< Kills with one or more scoring flags.
        Padding<0xA> Unknown20;             ///< Other kill categories.
        std::uint16_t Headshots;            ///< Kills carrying the headshot flag.

        /// @return Total kills, counting each special kill only once as in the USA score at 0x1FC69E.
        constexpr std::uint32_t GetKills() const noexcept
        {
            return static_cast<std::uint32_t>(OrdinaryKills) + SpecialKills;
        }
    };

    /// Statistics owner for the loaded mission.
    struct MissionScore
    {
        GPointer<MissionStatistics> Values; ///< Statistics for the active player.

        std::uint32_t KillFlags; ///< Kind of the current kill, cleared by the damage handler at 0x1E796D.

        /// Records a kill and updates the current streak (0x1FF640, ESI, plain ret).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<MissionScore>>)>::Resolved RecordKill;

        /// Cell read by the scoring paths.
        FOUNDRY_API static GPointer<GPointer<MissionScore>>::Resolved Current;
    };

    static_assert(offsetof(ObjectiveDefinition, Flags) == 0x15 && sizeof(Objective) == 12);
    static_assert(offsetof(ObjectiveActionData, Mode) == 0xC && offsetof(ObjectiveAction, Data) == 0x20);
    static_assert(offsetof(MissionStatistics, BestStreak) == 0x12 && offsetof(MissionStatistics, Counts) == 0x14);
    static_assert(offsetof(MissionStatistics, OrdinaryKills) == 0x1C && offsetof(MissionStatistics, SpecialKills) == 0x1E);
    static_assert(offsetof(MissionStatistics, Headshots) == 0x2A);
}
