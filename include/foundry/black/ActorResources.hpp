#pragma once

#include <foundry/black/AI.hpp>
#include <foundry/black/Muzzle.hpp>

/// @file
/// Storage the USA character, animation and AI constructors bind before a level starts.

namespace black
{
    /// Four lists of these records start at CharacterPool + 0x79A0. A soldier links to
    /// the list header, not to the array. The latter can move between insertions.
    struct CharacterList
    {
        std::uint32_t Policy;                ///< Zero selects the first entry. Other lists use a retirement policy.
        std::uint32_t Capacity;              ///< Number of pointer slots, including holes.
        std::uint32_t Count;                 ///< Occupied entries.
        GPointer<GPointer<Character>> Slots; ///< Sparse references to stable character records.

        /// Moves EBX to ESI and maintains both counts and the back link, AL at 0x1B67E8.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<Character>>, InRegister<bjit::guest::Register::ESI, GPointer<CharacterList>>)>::Resolved Insert;
    };

    /// USA 0x1CCAB3 and 0x1CCB33 append living and fading bodies to this sort buffer.
    struct ActorDetail
    {
        GPointer<Character> Body; ///< Soldier submitted to the detail selector.
        float Priority;           ///< Sort key computed from its projected size.
    };

    /// Character storage for a soldier. The player-only tail of Character is absent.
    /// The stride and virtual table are set by 0x20BE02 and the list link by 0x1B67D9.
    struct Soldier
    {
        GPointer<ScriptObjectMethods> Methods; ///< Same methods for every soldier, regardless of model.
        Padding<0x250 - 4> Unknown4;           ///< Common character data.
        GPointer<CharacterList> List;          ///< Current owner, null before insertion.
        Padding<0x3C0 - 0x254> Unknown254;     ///< Remaining common character data.

        /// Initializes a fresh record (EBX and player flag at 0x1E6A08, ret 4).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Soldier>>, std::uint32_t)>::Resolved Initialize;
    };

    /// Space for the complete rig including its private animation state at +0x234.
    struct SoldierRig
    {
        Padding<0x240> Unknown0; ///< One slot in the weapon animation pool.
        /// Initializes the palette and sockets (ESI and detail flag at 0x1E05D9, ret 4).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<SoldierRig>>, std::uint32_t)>::Resolved Initialize;
    };

    /// Native animation scratch tables. 0x17C3A0 builds one pointer per fixed-size block,
    /// while 0x17EC0A and 0x17EEA3 allocate primary and transition blocks independently.
    struct AnimationStorage
    {
        Padding<0x70> Unknown0;                    ///< Current weapon animations.
        std::array<GPointer<SoldierRig>, 33> Rigs; ///< Player and the original soldiers.
        std::uint32_t Assigned;                    ///< Rig cursor at 0x1E05BE.
        Padding<0x8F8 - 0xF8> UnknownF8;           ///< Animation resources.
        std::int32_t Selected;                     ///< Scratch slot in use by an animation operation.
        GPointer<GPointer<std::byte>> Blocks;      ///< Working memory by index.
        GPointer<GPointer<std::byte>> Active;      ///< Block or null when the index is free.
        GPointer<std::byte> Storage;               ///< Allocation used to reset the inline slots.
        std::uint32_t Stride;                      ///< Bytes in each block.
        std::uint32_t Capacity;                    ///< Length of both tables.

        /// Global manager used by the character constructor at 0x1E05B2.
        FOUNDRY_API static GPointer<GPointer<AnimationStorage>>::Resolved Current;
    };

    /// Behaviour bound at 0x189A33 and released at 0x1899BF.
    struct AgentBehaviour
    {
        Padding<0x20> Unknown0;    ///< Native behaviour state.
        GPointer<Character> Owner; ///< Reciprocal owner, or null after detachment.
    };

    /// Character prefix inspected by the behaviour allocator at 0x18997E.
    struct AgentBinding
    {
        Padding<0x344> Unknown0;       ///< Fields preceding the borrowed behaviour.
        GPointer<AgentBehaviour> Slot; ///< Set by the weapon-independent AI allocator.
    };

    static_assert(offsetof(AgentBehaviour, Owner) == 0x20 && offsetof(AgentBinding, Slot) == 0x344);

    /// Group of per-agent behaviours managed by BLACK's navigation runtime.
    struct BehaviourGroup
    {
        Padding<0x74> Unknown0;              ///< Group configuration.
        GPointer<void> World;                ///< Registered navigation world at 0x197AA2.
        Padding<4> Unknown78;                ///< Remaining registration state.
        GPointer<GPointer<void>> Behaviours; ///< Same field as AIManager::Behaviours.
        GPointer<std::uint8_t> Used;         ///< One ownership byte per entry.
        std::uint32_t Count;                 ///< Behaviour slots.

        /// Creates the group's native behaviour objects (group on stack at 0x1AE835, ret 4).
        FOUNDRY_API static GFunction<bool(GPointer<BehaviourGroup>)>::Resolved Construct;
        /// Detaches the character's behaviour and returns its slot.
        /// @note USA 0x1ABD13 passes the group in ECX and the character on the stack, ret 4.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<BehaviourGroup>>, GPointer<Character>)>::Resolved Release;

        /// Initializes AI manager resources, including the two actions per brain (ESI at 0x20C398).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<AIManager>>)>::Resolved Initialize;
    };

    static_assert(sizeof(CharacterList) == 16 && offsetof(CharacterList, Slots) == 12);
    static_assert(sizeof(ActorDetail) == 8 && offsetof(ActorDetail, Priority) == 4);
    static_assert(sizeof(Soldier) == 0x3C0 && offsetof(Soldier, List) == 0x250);
    static_assert(sizeof(SoldierRig) == 0x240 && sizeof(WeaponRig) <= sizeof(SoldierRig));
    static_assert(offsetof(AnimationStorage, Assigned) == 0xF4 && offsetof(AnimationStorage, Blocks) == 0x8FC && offsetof(AnimationStorage, Capacity) == 0x90C);
    static_assert(offsetof(BehaviourGroup, Behaviours) == 0x7C && offsetof(BehaviourGroup, Count) == 0x84);
}
