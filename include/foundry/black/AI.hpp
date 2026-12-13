#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's AI: the brains that run its characters, and what they target (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // One of the targets a brain weighs.
    struct TargetRecord
    {
        // The target's Character::TargetID, or below 0 for none.
        std::int32_t ID;
        Padding<0x06 - 0x04> Unknown4;
        // Whether the brain sees it.
        std::uint8_t Visible;
        Padding<0x0C - 0x07> Unknown7;
        // How much the brain wants it; the most wanted is selected.
        float Score;
        Padding<0x18 - 0x10> Unknown10;
        float Distance;
        Padding<0x60 - 0x1C> Unknown1C;

        // Scores the record in EDI, of the targets given (0x193CF0). Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<TargetRecord>>, GPointer<std::array<TargetRecord, 3>>)>::Resolved ScoreTargets;
    };

    static_assert(sizeof(TargetRecord) == 0x60 && offsetof(TargetRecord, Visible) == 0x06 && offsetof(TargetRecord, Score) == 0x0C && offsetof(TargetRecord, Distance) == 0x18);

    // One of the ways a brain fires, which Behaviour points at while it fires so.
    struct FiringBehaviour
    {
        Padding<0x04> Unknown0;
    };

    // The AI's brain for one character.
    struct AIBrain
    {
        // Kind's, for a brain the AI runs.
        static constexpr std::uint32_t Artificial = 1;
        // Type's: the squad's, Matt, Tom and Cae, and from FirstEnemy the enemies'.
        static constexpr std::uint32_t FirstSquad = 0x1D;
        static constexpr std::uint32_t FirstEnemy = 0x24;

        Padding<0x88> Unknown0;
        std::uint8_t InUse;
        Padding<0x8C - 0x89> Unknown89;
        GPointer<Character> Body;
        std::uint32_t Kind;
        Padding<0x160 - 0x94> Unknown94;
        std::array<TargetRecord, 3> Targets;
        // The record in Targets it goes after, or below 0.
        std::int32_t Selected;
        Padding<0x2D0 - 0x284> Unknown284;
        FiringBehaviour Bursts;
        Padding<0x3A0 - 0x2D4> Unknown2D4;
        FiringBehaviour SingleShots;
        Padding<0x410 - 0x3A4> Unknown3A4;
        FiringBehaviour Rocket;
        Padding<0x4A0 - 0x414> Unknown414;
        FiringBehaviour Sniping;
        Padding<0x648 - 0x4A4> Unknown4A4;
        // How it fires: one of the behaviours above, another of its own, which sweeps, or
        // null while it holds its fire.
        GPointer<const FiringBehaviour> Behaviour;
        Padding<0x6DD - 0x64C> Unknown64C;
        // Set while it pulls the trigger.
        std::uint8_t Trigger;
        Padding<0xCA8 - 0x6DE> Unknown6DE;
        // The character it runs.
        std::uint32_t Type;
        Padding<0xED0 - 0xCAC> UnknownCAC;
        // Its states, outermost first, Depth of them, by the game's table of 74.
        std::array<std::uint32_t, 8> States;
        Padding<0x1390 - 0xEF0> UnknownEF0;
        std::uint32_t Depth;
        Padding<0x1F04 - 0x1394> Unknown1394;
        // Its index in AIManager::Brains.
        std::uint32_t Index;
        Padding<0x1FD0 - 0x1F08> Unknown1F08;
        // Set to take its character out of the level, as the level's scripts do.
        std::uint8_t Remove;
        Padding<0x1FE0 - 0x1FD1> Unknown1FD1;

        // Thinks for the brain in ECX, once a frame for each (0x1E5F70). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<AIBrain>>)>::Resolved Think;
        // (targets, target ID, update): adds the target to the brain's targets, or updates
        // it; refuses a target of the brain's own group. 0 or more where it took it
        // (0x1A7930).
        FOUNDRY_API static GFunction<std::int32_t(GPointer<std::array<TargetRecord, 3>>, std::int32_t, std::uint32_t)>::Resolved Remember;

        // Whether it runs a character as the AI.
        bool IsRunning() const noexcept
        {
            return InUse != 0 && Kind == Artificial && Body && Body->Brain.Get() == this;
        }
    };

    static_assert(offsetof(AIBrain, InUse) == 0x88 && offsetof(AIBrain, Body) == 0x8C && offsetof(AIBrain, Kind) == 0x90 && offsetof(AIBrain, Targets) == 0x160);
    static_assert(offsetof(AIBrain, Selected) == 0x280 && offsetof(AIBrain, Bursts) == 0x2D0 && offsetof(AIBrain, SingleShots) == 0x3A0 && offsetof(AIBrain, Rocket) == 0x410 && offsetof(AIBrain, Sniping) == 0x4A0);
    static_assert(offsetof(AIBrain, Behaviour) == 0x648 && offsetof(AIBrain, Trigger) == 0x6DD && offsetof(AIBrain, Type) == 0xCA8 && offsetof(AIBrain, States) == 0xED0);
    static_assert(offsetof(AIBrain, Depth) == 0x1390 && offsetof(AIBrain, Index) == 0x1F04 && offsetof(AIBrain, Remove) == 0x1FD0 && sizeof(AIBrain) == 0x1FE0);

    // The AI, with a brain for each character it can run at once, the squad's included.
    struct AIManager
    {
        Padding<0x2B00> Unknown0;
        std::array<AIBrain, 16> Brains;

        FOUNDRY_API static GPointer<GPointer<AIManager>>::Resolved Current;

        static AIManager* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(AIManager, Brains) == 0x2B00);
}
