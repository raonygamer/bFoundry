#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Physics.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's AI, the brains that run its characters and the targets they consider (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// One candidate for a brain's attention.
    ///
    /// @note The USA scoring routine at 0x193CF0 takes one record and the three-entry table.
    struct TargetRecord
    {
        /// The target's Character::TargetID, or below 0 for none.
        std::int32_t ID;
        Padding<0x06 - 0x04> Unknown4; ///< Unmapped bytes before Visible.
        /// Whether the brain sees it.
        std::uint8_t Visible;
        Padding<0x0C - 0x07> Unknown7; ///< Unmapped bytes before Score.
        /// How much the brain wants it; the most wanted is selected.
        float Score;
        Padding<0x18 - 0x10> Unknown10; ///< Unmapped bytes before Distance.
        float Distance;                 ///< Separation from this candidate as tracked by the brain.
        Padding<0x60 - 0x1C> Unknown1C; ///< Unmapped bytes to the end of TargetRecord.

        /// Weighs one candidate against the supplied table.
        ///
        /// @note Scores the record in EDI, of the targets given (0x193CF0). Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<TargetRecord>>, GPointer<std::array<TargetRecord, 3>>)>::Resolved ScoreTargets;
    };

    static_assert(sizeof(TargetRecord) == 0x60 && offsetof(TargetRecord, Visible) == 0x06 && offsetof(TargetRecord, Score) == 0x0C && offsetof(TargetRecord, Distance) == 0x18);

    /// One of the ways a brain fires, which Behaviour points at while it fires so.
    struct FiringBehaviour
    {
        Padding<0x04> Unknown0; ///< Unmapped bytes to the end of FiringBehaviour.
    };

    /// The AI's brain for one character.
    struct AIBrain
    {
        /// Kind's, for a brain the AI runs.
        static constexpr std::uint32_t Artificial = 1;
        /// Type's: the squad's, Matt, Tom and Cae, and from FirstEnemy the enemies'.
        static constexpr std::uint32_t FirstSquad = 0x1D;
        static constexpr std::uint32_t FirstEnemy = 0x24; ///< First character type in the enemy range.

        Padding<0x88> Unknown0;              ///< Unmapped bytes before InUse.
        std::uint8_t InUse;                  ///< Whether the manager has assigned this slot.
        Padding<0x8C - 0x89> Unknown89;      ///< Unmapped bytes before Body.
        GPointer<Character> Body;            ///< Character controlled by this brain.
        std::uint32_t Kind;                  ///< Controller category, Artificial for an AI character.
        Padding<0x160 - 0x94> Unknown94;     ///< Unmapped bytes before Targets.
        std::array<TargetRecord, 3> Targets; ///< Candidates compared by ScoreTargets.
        /// The record in Targets it goes after, or below 0.
        std::int32_t Selected;
        Padding<0x2D0 - 0x284> Unknown284; ///< Unmapped bytes before Bursts.
        FiringBehaviour Bursts;            ///< Behaviour selected for bursts.
        Padding<0x3A0 - 0x2D4> Unknown2D4; ///< Unmapped bytes before SingleShots.
        FiringBehaviour SingleShots;       ///< Behaviour selected for individual shots.
        Padding<0x410 - 0x3A4> Unknown3A4; ///< Unmapped bytes before Rocket.
        FiringBehaviour Rocket;            ///< Behaviour selected for rocket attacks.
        Padding<0x4A0 - 0x414> Unknown414; ///< Unmapped bytes before Sniping.
        FiringBehaviour Sniping;           ///< Behaviour selected for sniping.
        Padding<0x648 - 0x4A4> Unknown4A4; ///< Unmapped bytes before Behaviour.
        /// How it fires: one of the behaviours above, another of its own, which sweeps, or null while it holds
        /// its fire.
        GPointer<const FiringBehaviour> Behaviour;
        Padding<0x6DD - 0x64C> Unknown64C; ///< Unmapped bytes before Trigger.
        /// Set while it pulls the trigger.
        std::uint8_t Trigger;
        Padding<0xCA8 - 0x6DE> Unknown6DE; ///< Unmapped bytes before Type.
        /// The character it runs.
        std::uint32_t Type;
        Padding<0xED0 - 0xCAC> UnknownCAC; ///< Unmapped bytes before States.
        /// Its states, outermost first, Depth of them, by the game's table of 74.
        std::array<std::uint32_t, 8> States;
        Padding<0x1390 - 0xEF0> UnknownEF0;   ///< Unmapped bytes before Depth.
        std::uint32_t Depth;                  ///< Number of active entries in States.
        Padding<0x1F04 - 0x1394> Unknown1394; ///< Unmapped bytes before Index.
        /// Its index in AIManager::Brains.
        std::uint32_t Index;
        Padding<0x1FD0 - 0x1F08> Unknown1F08; ///< Unmapped bytes before Remove.
        /// Set to take its character out of the level, as the level's scripts do.
        std::uint8_t Remove;
        Padding<0x1FE0 - 0x1FD1> Unknown1FD1; ///< Unmapped bytes to the end of AIBrain.

        /// Advances this character's decision for the frame.
        ///
        /// @note Thinks for the brain in ECX, once a frame for each (0x1E5F70). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<AIBrain>>)>::Resolved Think;
        /// Adds or updates a target by ID, returning a negative result on rejection.
        ///
        /// @note (targets, target ID, update): adds the target to the brain's targets, or updates it; refuses a
        ///       target of the brain's own group. 0 or more where it took it (0x1A7930).
        FOUNDRY_API static GFunction<std::int32_t(GPointer<std::array<TargetRecord, 3>>, std::int32_t, std::uint32_t)>::Resolved Remember;

        /// Checks both sides of the link to the character.
        ///
        /// @return True for an occupied AI slot whose character still points back to it.
        bool IsRunning() const noexcept
        {
            return InUse != 0 && Kind == Artificial && Body && Body->Brain.Get() == this;
        }
    };

    static_assert(offsetof(AIBrain, InUse) == 0x88 && offsetof(AIBrain, Body) == 0x8C && offsetof(AIBrain, Kind) == 0x90 && offsetof(AIBrain, Targets) == 0x160);
    static_assert(offsetof(AIBrain, Selected) == 0x280 && offsetof(AIBrain, Bursts) == 0x2D0 && offsetof(AIBrain, SingleShots) == 0x3A0 && offsetof(AIBrain, Rocket) == 0x410 && offsetof(AIBrain, Sniping) == 0x4A0);
    static_assert(offsetof(AIBrain, Behaviour) == 0x648 && offsetof(AIBrain, Trigger) == 0x6DD && offsetof(AIBrain, Type) == 0xCA8 && offsetof(AIBrain, States) == 0xED0);
    static_assert(offsetof(AIBrain, Depth) == 0x1390 && offsetof(AIBrain, Index) == 0x1F04 && offsetof(AIBrain, Remove) == 0x1FD0 && sizeof(AIBrain) == 0x1FE0);

    /// An AI brain's hearing, which the noises it hears reach.
    ///
    /// @note At +0x700 in each of the AI manager's brains: a shot's notice hands every running brain's to the
    ///       shot's hearing (0x1A2318), which reads the brain through it (0x19FEE8, 0x1A0014).
    struct Hearing
    {
        /// The noise of a suppressed shot. The shot's hearing chooses it for a shooter whose weapon in hand is
        /// suppressed (0x19FEAD), whose shots also have the MZ_TSUP_V01 flash (0x1DB8BF).
        static constexpr std::uint32_t SuppressedShot = 1;
        /// The noise of a shot.
        static constexpr std::uint32_t Shot = 2;
        /// The noise of a loud shot close to the brain's character.
        static constexpr std::uint32_t CloseShot = 3;
        /// The noise of a surface struck at a point, louder the nearer it is: the AI manager's notice (0x197F70),
        /// sent beside a struck surface's impact sounds (0x1681E9 to 0x168210), and from 0x165BE4.
        static constexpr std::uint32_t Impact = 6;

        GPointer<AIBrain> Brain; ///< The brain it belongs to.

        /// Registers a noise the brain hears: its class, where it was, how loud and who made it.
        ///
        /// @note (position in EBX, hearing in ESI, class in EDI, loudness, maker): from the shot's hearing
        ///       (0x1A0042) for the shot classes, and from the brain's noise method (0x1CC91B, the brain vtable's
        ///       +0x10) for the others: the player's presence (4 and 5, 0x19FD80), Impact, a shot's path passing
        ///       close (7 and 11, 0x195120), being hit (9, 0x1DFA34). Does nothing for a loudness of zero or less
        ///       (0x195454). The maker may be null: the brain reads only its group (+0x39C, 0x186E30) and compares
        ///       it with the makers of the noises it remembers. Ret 8.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<const Vector4>>, InRegister<bjit::guest::Register::ESI, GPointer<Hearing>>, InRegister<bjit::guest::Register::EDI, std::uint32_t>, float, GPointer<Character>)>::Resolved Register;
    };

    static_assert(offsetof(Hearing, Brain) == 0);

    /// The AI, with a brain for each character it can run at once, the squad's included.
    struct AIManager
    {
        Padding<0xFA4> Unknown0; ///< Unmapped prefix.
        /// Context passed by address to character creation at 0x1B3054.
        std::uint32_t SpawnContext;
        Padding<0x2B00 - 0xFA8> UnknownFA8; ///< Unmapped bytes before Brains.
        std::array<AIBrain, 16> Brains;     ///< Slots shared by squad members and enemies.

        Padding<0x22CDC - 0x22900> Unknown22900; ///< Unmapped bytes before Free.
        GPointer<AIBrain> Free;                  ///< Head of the free list consumed at 0x1AF893.

        /// Guest cell holding the active AI manager.
        FOUNDRY_API static GPointer<GPointer<AIManager>>::Resolved Current;

        /// Follows the resolved manager cell.
        ///
        /// @return The game's manager, or null while the cell is empty.
        static AIManager* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(AIManager, SpawnContext) == 0xFA4 && offsetof(AIManager, Brains) == 0x2B00 && offsetof(AIManager, Free) == 0x22CDC);
}
