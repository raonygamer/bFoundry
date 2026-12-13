#pragma once

#include <foundry/black/AI.hpp>

/// @file
/// BLACK's script object table and character creation records (USA default.xbe).

namespace black
{
    /// The two words consumed by the character dispatcher's enemy branches.
    ///
    /// @note The table at 0x1B2D00 maps kinds 0 through 2 to the squad and 3 through 9 to AI types 0x24 through 0x2A.
    struct CharacterDefinition
    {
        static constexpr std::uint32_t FirstEnemy = 3; ///< First enemy branch.
        static constexpr std::uint32_t LastEnemy = 9;  ///< Last valid dispatch index.
        std::uint32_t Kind;                            ///< Index in the dispatcher.
        GPointer<void> Profile;                        ///< Mission-owned character attributes.
    };

    static_assert(sizeof(CharacterDefinition) == 8 && offsetof(CharacterDefinition, Profile) == 4);

    /// A scripted creation point. The mission owns the definition, route and original actor.
    ///
    /// @note 0x1B3030 passes these fields to Create, then records the result at +0x24. The caller at 0x1B30D2
    /// decrements the mission's remaining count only for that scripted path.
    struct CharacterSpawn
    {
        Padding<0x10> Unknown0;                   ///< Unmapped prefix.
        GPointer<void> Route;                     ///< Script link in EBX.
        std::uint8_t Index;                       ///< Link index in ECX.
        Padding<0x18 - 0x15> Unknown15;           ///< Unmapped bytes before Definition.
        GPointer<CharacterDefinition> Definition; ///< Kind and attributes.
        GPointer<void> Data;                      ///< Level context shared by spawn points.
        Padding<0x24 - 0x20> Unknown20;           ///< Unmapped bytes before Actor.
        GPointer<Character> Actor;                ///< Actor tracked by this script.
        Padding<0x29 - 0x28> Unknown28;           ///< Unmapped byte before Tag.
        std::uint8_t Tag;                         ///< Low byte passed in EDX.
        Padding<0x38 - 0x2A> Unknown2A;           ///< Unmapped bytes before Group.
        std::uint32_t Group;                      ///< Group argument in EDI.
        Padding<0x40 - 0x3C> Unknown3C;           ///< Unmapped bytes before Model.
        std::array<std::uint32_t, 2> Model;       ///< Optional model key, defaulting to the profile at 0x1B2668.

        /// Creates an independent character and returns null when the game's pools cannot supply it.
        ///
        /// @note 0x1B305A passes four registers followed by five stack words. The enemy paths return the
        /// character at brain + 0x8C, for example at 0x1B295C.
        FOUNDRY_API static GFunction<GPointer<Character>(InRegister<bjit::guest::Register::EBX, GPointer<void>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>, InRegister<bjit::guest::Register::EDI, std::uint32_t>, InRegister<bjit::guest::Register::EDX, std::uint32_t>, GPointer<std::uint32_t>, GPointer<CharacterDefinition>, GPointer<void>, std::uint32_t, std::uint32_t)>::Resolved Create;
    };

    static_assert(offsetof(CharacterSpawn, Route) == 0x10 && offsetof(CharacterSpawn, Index) == 0x14 && offsetof(CharacterSpawn, Definition) == 0x18 && offsetof(CharacterSpawn, Data) == 0x1C);
    static_assert(offsetof(CharacterSpawn, Actor) == 0x24 && offsetof(CharacterSpawn, Tag) == 0x29 && offsetof(CharacterSpawn, Group) == 0x38 && offsetof(CharacterSpawn, Model) == 0x40);

    /// Script object lists for the current mission.
    ///
    /// @note 0x1E822E visits the sparse array at +0x78 and calls 0x1B3070 on each populated slot.
    struct MissionObjects
    {
        Padding<0x18> Unknown0;                                                  ///< Unmapped prefix.
        std::uint16_t SpawnCount;                                                ///< Slots including holes.
        Padding<0x78 - 0x1A> Unknown1A;                                          ///< Unmapped bytes before Spawns.
        GPointer<GPointer<CharacterSpawn>> Spawns;                               ///< Scene-owned spawn records.
        FOUNDRY_API static GPointer<GPointer<MissionObjects>>::Resolved Current; ///< Active object table.

        /// Reads the active mission table.
        ///
        /// @return Borrowed table or null outside its lifetime.
        static MissionObjects* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }
    };

    static_assert(offsetof(MissionObjects, SpawnCount) == 0x18 && offsetof(MissionObjects, Spawns) == 0x78);

    /// The game's active character list.
    ///
    /// @note Before creating a character, 0x1E6860 compares the count at +0x79B8 to the capacity at +0x79B4.
    /// When full it can retire an existing character to make room.
    struct CharacterPool
    {
        Padding<0x79B4> Unknown0;                                               ///< Unmapped prefix.
        std::uint32_t Capacity;                                                 ///< Size of the active list.
        std::uint32_t Count;                                                    ///< Occupied entries.
        FOUNDRY_API static GPointer<GPointer<CharacterPool>>::Resolved Current; ///< Pool passed to 0x1DF440.

        /// Locates the active pool.
        ///
        /// @return Borrowed pool or null during teardown.
        static CharacterPool* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }
    };

    static_assert(offsetof(CharacterPool, Capacity) == 0x79B4 && offsetof(CharacterPool, Count) == 0x79B8);
}
