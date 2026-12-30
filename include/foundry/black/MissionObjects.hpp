#pragma once

#include <foundry/black/AI.hpp>
#include <foundry/black/ActorResources.hpp>
#include <foundry/black/ScriptObject.hpp>
#include <foundry/black/UnitFile.hpp>

#include <span>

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

    /// A scripted creation point: makes its characters one after another, each once the last is dead.
    ///
    /// @note 0x1B3030 passes these fields to Create, then records the result at +0x24. The caller at 0x1B30D2
    /// decrements the mission's remaining count only for that scripted path.
    struct CharacterSpawn
    {
        static constexpr std::uint32_t Unlimited = 0xFFFFFFFF; ///< Remaining of a spawn that never runs out.

        ScriptObject Object;                      ///< Its key, and the links its characters fire as they die.
        GPointer<CharacterDefinition> Definition; ///< Kind and attributes.
        GPointer<void> Data;                      ///< Level context shared by spawn points.
        GPointer<SpawnRecord> Record;             ///< The definition's attributes, as Initialize was given them.
        GPointer<Character> Actor;                ///< Actor tracked by this script.
        std::uint8_t Enabled;                     ///< Whether it makes characters, which a trigger toggles.
        std::uint8_t Tag;                         ///< Low byte passed in EDX.
        std::uint8_t Allowed;                     ///< Whether the record has the game's difficulty (0x1891F2).
        std::uint8_t Open;                        ///< Cleared and set by the script's gates (0x1B7BF0).
        std::uint32_t Remaining;                  ///< Characters left to make, or Unlimited.
        float Delay;                              ///< Seconds until the next one, counted down while it could be made.
        float Interval;                           ///< Seconds from one to the next.
        std::uint32_t Group;                      ///< The unit it belongs to.
        std::uint32_t Mode;                       ///< One to stop after each character until triggered again (0x1B30FD).
        std::array<std::uint32_t, 2> Order;       ///< The order its characters start with, or zero for the record's.

        /// Creates an independent character and returns null when the game's pools cannot supply it.
        ///
        /// @note 0x1B305A passes four registers followed by five stack words. The enemy paths return the
        /// character at brain + 0x8C, for example at 0x1B295C. The last two words are an order's key, replacing the
        /// record's when not zero (0x1B2664).
        FOUNDRY_API static GFunction<GPointer<Character>(InRegister<bjit::guest::Register::EBX, GPointer<void>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>, InRegister<bjit::guest::Register::EDI, std::uint32_t>, InRegister<bjit::guest::Register::EDX, std::uint32_t>, GPointer<std::uint32_t>, GPointer<CharacterDefinition>, GPointer<void>, std::uint32_t, std::uint32_t)>::Resolved Create;

        /// Makes the brain and character of an enemy, where every enemy kind's branch of Create ends.
        ///
        /// @note (record in ESI, context, AI type, definition, order low and high, weapon low and high, group, links,
        ///       link count, tag): ret 0x2C. The weapon is the level's for the enemy's class (LevelDat.bin's +0x2C8 to
        ///       +0x2F0, as at 0x1B276F) but for the heavy's, its record's (0x1B2870). Returns null when the pools are
        ///       full (0x1E6860).
        FOUNDRY_API static GFunction<GPointer<AIBrain>(InRegister<bjit::guest::Register::ESI, GPointer<SpawnRecord>>, GPointer<std::uint32_t>, std::uint32_t, GPointer<CharacterDefinition>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, GPointer<void>, std::uint32_t, std::uint32_t)>::Resolved Enlist;

        /// Readies a spawn as its unit starts, from its definition.
        ///
        /// @note (definition in EAX, spawn in ECX, key low and high, data, record, group): ret 0x14. Leaves Links as
        ///       they are. Called for each spawn of the unit's script (0x1E1900), and reads the game's difficulty
        ///       against the record's (0x1891CB).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<CharacterDefinition>>, InRegister<bjit::guest::Register::ECX, GPointer<CharacterSpawn>>, std::uint32_t, std::uint32_t, GPointer<void>, GPointer<SpawnRecord>, std::uint32_t)>::Resolved Initialize;

        /// Makes the spawn's next character when it is due.
        ///
        /// @note (spawn in EAX): the scripts' update calls it for every spawn each frame (0x1E824A). One the pools
        ///       refuse is asked for again up to half a second later (0x1B310D).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<CharacterSpawn>>)>::Resolved Update;

        /// Attempts the current script spawn (ESI, 0x1B3030, plain ret), returning success in AL and storing the result in Actor.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<CharacterSpawn>>)>::Resolved Spawn;
        /// The virtual table of a spawn, for one made outside a level's script.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Methods;
    };

    static_assert(offsetof(CharacterSpawn, Definition) == 0x18 && offsetof(CharacterSpawn, Data) == 0x1C && offsetof(CharacterSpawn, Record) == 0x20);
    static_assert(offsetof(CharacterSpawn, Actor) == 0x24 && offsetof(CharacterSpawn, Tag) == 0x29 && offsetof(CharacterSpawn, Remaining) == 0x2C && offsetof(CharacterSpawn, Group) == 0x38);
    static_assert(offsetof(CharacterSpawn, Order) == 0x40 && sizeof(CharacterSpawn) == 0x48);

    /// An order to hold a point: the character goes there and fights from within the record's radius of it.
    ///
    /// @note One of the kinds of order a character can start with. A brain looks its order up by key
    ///       (MissionObjects::FindOrder) and gives it to the behaviour at Behaviour (0x193953). Made at 0x197300 and
    ///       0x1ABB70.
    struct HoldOrder
    {
        static constexpr std::uint32_t HoldBehaviour = 2; ///< Behaviour of a hold order (0x1ABB86).

        ScriptObject Object;            ///< Its key.
        GPointer<void> Data;            ///< The script header its record belongs to, which its animations index.
        std::uint16_t Unknown1C;        ///< Cleared (0x1ABB93).
        Padding<0x20 - 0x1E> Unknown1E; ///< Unmapped bytes before Behaviour.
        std::uint32_t Behaviour;        ///< Which of the brain's behaviours carries it out.
        Padding<0x28 - 0x24> Unknown24; ///< Unmapped bytes before Animations.
        GPointer<void> Animations;      ///< The order in which its animations play, or null without any (0x197319).
        std::uint32_t AnimationCount;   ///< How many there are, set only with Animations.
        GPointer<HoldRecord> Record;    ///< The point and how to hold it.
        Padding<0x38 - 0x34> Unknown34; ///< Unmapped bytes to the end of HoldOrder.

        /// The virtual table of a hold order.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Methods;
    };

    static_assert(offsetof(HoldOrder, Data) == 0x18 && offsetof(HoldOrder, Behaviour) == 0x20 && offsetof(HoldOrder, Animations) == 0x28);
    static_assert(offsetof(HoldOrder, Record) == 0x30 && sizeof(HoldOrder) == 0x38);

    struct AreaTrigger;

    /// Actions that retain a pointer to their unit's inline script header.
    ///
    /// @note USA 0x1B9E95, 0x1B9B39, 0x1B97C9, 0x1B9949 and 0x1B7CB9
    ///       save the third argument here. 0x1C2013 uses it to find an order.
    struct UnitAction
    {
        ScriptObject Object;   ///< Action and links.
        Padding<8> Unknown18;  ///< Parameters and flags.
        GPointer<void> Script; ///< Address from UnitSlot::GetScript.
        GPointer<void> Data;   ///< Action record in the stage.

        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type27; ///< Table set at 0x1D7DAF.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type39; ///< Table set at 0x1D82BD.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type40; ///< Table set at 0x1D82E4.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type41; ///< Table set at 0x1D830B.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type42; ///< Table set at 0x1D8332.
    };

    static_assert(offsetof(UnitAction, Script) == 0x20 && sizeof(UnitAction) == 0x28);

    /// Script object lists for the current mission.
    ///
    /// @note The two sparse spawn tables at +0x78 and +0x7C are updated by 0x1E824A and 0x1E826F.
    ///       0x1E7FF0 also walks the two lists of area triggers starting at +0x48.
    struct MissionObjects
    {
        using Counts = std::array<std::uint16_t, 2>;                             ///< Number of entries on each side of one pair.
        using Lists = std::array<GPointer<GPointer<ScriptObject>>, 2>;           ///< Independently assigned pair of lists.
        std::array<std::uint16_t, 2> TriggerCounts;                              ///< Area counts in each resident list.
        std::array<Counts, 5> LogicCounts;                                       ///< Capacities for Logic.
        std::uint16_t SpawnCount;                                                ///< Slots including holes.
        std::uint16_t OtherSpawnCount;                                           ///< Slots in the second spawn list.
        Counts EffectCounts;                                                     ///< Capacities for Effects.
        Counts PropCounts;                                                       ///< Prop counts stored at 0x1E228D and 0x1E2299.
        std::array<Counts, 3> OtherEffectCounts;                                 ///< Capacities for OtherEffects.
        std::array<Counts, 6> OtherCounts;                                       ///< Capacities for Other.
        std::array<GPointer<GPointer<AreaTrigger>>, 2> Triggers;                 ///< Area lists per resident unit.
        std::array<Lists, 5> Logic;                                              ///< Object lists registered at 0x1E2121 through 0x1E21C2.
        GPointer<GPointer<CharacterSpawn>> Spawns;                               ///< Scene-owned spawn records.
        GPointer<GPointer<CharacterSpawn>> OtherSpawns;                          ///< Second resident list.
        Lists Effects;                                                           ///< Lists updated at 0x1E827D.
        std::array<Lists, 3> OtherEffects;                                       ///< Lists updated at 0x1E8322 through 0x1E8536.
        Lists Props;                                                             ///< Prop objects registered at 0x1E2287 and 0x1E2293.
        std::array<Lists, 6> Other;                                              ///< Remaining pairs including volumes and orders.
        FOUNDRY_API static GPointer<GPointer<MissionObjects>>::Resolved Current; ///< Active object table.

        /// Advances the current unit's script by one step of the level's clock: its areas, spawns, counters and the rest.
        ///
        /// @note (objects in ESI, seconds, the world's movement of the step): ret 8, once for each step the world takes
        ///       (0x1F12A6) and so never while the game is paused. The spawns come near its end (0x1E822E).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<MissionObjects>>, float, GPointer<void>)>::Resolved Update;

        /// Updates the continuous areas this step (ESI, movement, ret 4, 0x1F10B7).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<MissionObjects>>, GPointer<void>)>::Resolved UpdateContinuous;
        /// Clears the disappearing actor's bit in both target lists (EAX, ECX, plain ret, 0x1AB977).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<MissionObjects>>, InRegister<bjit::guest::Register::ECX, GPointer<Character>>)>::Resolved ClearTarget;
        /// Looks up a target volume by script key (EAX, low and high, ret 8, 0x1930B3).
        FOUNDRY_API static GFunction<GPointer<ScriptObject>(InRegister<bjit::guest::Register::EAX, GPointer<MissionObjects>>, std::uint32_t, std::uint32_t)>::Resolved FindTarget;
        /// Looks up a trigger by script key (EAX, low and high, ret 8, 0x1A6D81).
        FOUNDRY_API static GFunction<GPointer<AreaTrigger>(InRegister<bjit::guest::Register::EAX, GPointer<MissionObjects>>, std::uint32_t, std::uint32_t)>::Resolved FindArea;

        /// Finds an order of a unit's script by its key.
        ///
        /// @note (inline header from UnitSlot::GetScript in EAX, key low and high): ret 8, over the list at +0x3C of +0x7C orders. The brains' setup
        ///       asks each resident unit in turn (0x193934), and so does the script's change of orders (0x1C2016).
        FOUNDRY_API static GFunction<GPointer<ScriptObject>(InRegister<bjit::guest::Register::EAX, GPointer<MissionObjects>>, std::uint32_t, std::uint32_t)>::Resolved FindOrder;

        /// Reads the active mission table.
        ///
        /// @return Borrowed table or null outside its lifetime.
        static MissionObjects* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }
    };

    static_assert(offsetof(MissionObjects, TriggerCounts) == 0 && offsetof(MissionObjects, Triggers) == 0x48);
    static_assert(offsetof(MissionObjects, OtherSpawnCount) == 0x1A && offsetof(MissionObjects, OtherSpawns) == 0x7C);
    static_assert(offsetof(MissionObjects, SpawnCount) == 0x18 && offsetof(MissionObjects, Spawns) == 0x78);
    static_assert(offsetof(MissionObjects, PropCounts) == 0x20 && offsetof(MissionObjects, Props) == 0xA0);
    static_assert(offsetof(MissionObjects, OtherCounts) == 0x30 && offsetof(MissionObjects, Other) == 0xA8 && sizeof(MissionObjects) == 0xD8);

    /// Transform block passed by the ally constructor (0x1B29D0).
    struct CharacterStart
    {
        Padding<0x10> Unknown0;  ///< Transform header.
        Vector4 Position;        ///< Aligned world position.
        Padding<0x20> Unknown20; ///< Additional placement data.
    };

    /// One cached character type (0x1C4C30).
    struct CharacterType
    {
        GPointer<void> Body;    ///< Loaded model.
        Padding<0x3C> Unknown4; ///< Remaining resources.
    };

    /// Hostile points found inside a sphere in the active character list.
    ///
    /// @note USA 0x1C31C8 appends a chest-height position and 0x1C31F2 stops after five.
    struct ThreatList
    {
        std::array<Vector4, 5> Points; ///< World positions for the responding characters.
        std::uint32_t Count;           ///< Number written, starting at the caller's initial count.

        /// Returns the nearest hostile inside the aligned sphere in ECX. Its fourth lane holds the radius.
        /// @note 0x1C2F3F loads the radius and 0x1C3019 selects the closest squared distance. Plain ret.
        FOUNDRY_API static GFunction<GPointer<Character>(InRegister<bjit::guest::Register::ECX, GPointer<Vector4>>)>::Resolved Nearest;
        /// Appends nearby hostiles to the list in EDX for the aligned sphere passed on the stack.
        /// @note 0x1C3185 reads the sphere. The routine returns with ret 4 at 0x1C320F.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDX, GPointer<ThreatList>>, GPointer<Vector4>)>::Resolved Gather;
    };

    static_assert(offsetof(ThreatList, Count) == 0x50 && sizeof(ThreatList) == 0x54);

    /// The game's active character list.
    ///
    /// @note Before creating a character, 0x1E6860 compares the count at +0x79B8 to the capacity at +0x79B4.
    /// When full it can retire an existing character to make room.
    struct CharacterPool
    {
        static constexpr std::uint32_t Limit = 32; ///< Number of character records handed to the free list at 0x1E6B14.
        Padding<0xA0> Unknown0;                    ///< Shared actor state.
        std::array<Soldier, Limit> Soldiers;       ///< Storage initialized at 0x1E6A00.
        std::array<ActorDetail, Limit> Detail;     ///< Original detail ranks at 0x1CCB8B.
        CharacterList Available;                   ///< Free body pointers. May include extra pages.
        std::uint32_t Policy;                      ///< Living list's selection policy.
        std::uint32_t Capacity;                    ///< Size of the active list.
        std::uint32_t Count;                       ///< Occupied entries.
        GPointer<GPointer<Character>> Living;      ///< Slots scanned by the mission and targeting routines (0x1C2F47).
        Padding<0x7A20 - 0x79C0> Unknown79C0;      ///< Other character lists.
        std::array<CharacterType, 44> Types;       ///< May retain old pointers, check CharacterModels::Has first.
        /// Makes an actor from the script source in ECX and counter in EDI (0x1AF880, ret 0x30).
        FOUNDRY_API static GFunction<GPointer<AIBrain>(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, InRegister<bjit::guest::Register::EDI, GPointer<std::uint32_t>>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, GPointer<CharacterStart>, std::uint64_t, std::uint32_t, GPointer<GPointer<ScriptObject>>, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved Create;
        /// Checks the living list in EDX, possibly retiring an actor if full (0x1E6860, AL).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EDX, GPointer<CharacterPool>>)>::Resolved MakeRoom;
        /// Returns the character and its AI resources to the pool (0x1DA1A0, ret 8).
        FOUNDRY_API static GFunction<void(GPointer<CharacterPool>, GPointer<Character>)>::Resolved Release;
        /// Releases characters owned by one unit (pool in ESI, unit in EBX, plain ret, 0x1EB427).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<CharacterPool>>, InRegister<bjit::guest::Register::EBX, std::int32_t>)>::Resolved ReleaseUnit;
        FOUNDRY_API static GPointer<GPointer<CharacterPool>>::Resolved Current; ///< Pool passed to 0x1DF440.

        /// @return Living list with nulls for unoccupied slots. Count excludes the holes.
        std::span<const GPointer<Character>> Active() const noexcept
        {
            if (!Living || Count > Capacity || (Capacity > Limit && (!Available.Slots || Capacity > Available.Capacity)))
                return {};
            return { Living.Get(), Capacity };
        }

        /// Locates the active pool.
        ///
        /// @return Borrowed pool or null during teardown.
        static CharacterPool* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }
    };

    static_assert(offsetof(CharacterPool, Soldiers) == 0xA0 && offsetof(CharacterPool, Detail) == 0x78A0 && offsetof(CharacterPool, Available) == 0x79A0);
    static_assert(offsetof(CharacterPool, Capacity) == 0x79B4 && offsetof(CharacterPool, Count) == 0x79B8 && offsetof(CharacterPool, Living) == 0x79BC);
    static_assert(offsetof(CharacterPool, Types) == 0x7A20 && sizeof(CharacterStart) == 0x40);
}
