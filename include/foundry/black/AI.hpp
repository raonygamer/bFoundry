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
        float LastSeen;                 ///< Simulation time of the last visible sample at USA 0x19F717.
        Padding<4> Unknown14;           ///< Unmapped bytes before Distance.
        float Distance;                 ///< Separation from this candidate as tracked by the brain.
        float LastRelevant;             ///< Time accepted by the current behaviour at USA 0x19F772. Used for the age penalty at 0x193E49.
        Padding<0x60 - 0x20> Unknown20; ///< Unmapped bytes to the end of TargetRecord.

        /// Weighs one candidate against the supplied table.
        ///
        /// @note Scores the record in EDI, of the targets given (0x193CF0). Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<TargetRecord>>, GPointer<std::array<TargetRecord, 3>>)>::Resolved ScoreTargets;
    };

    static_assert(sizeof(TargetRecord) == 0x60 && offsetof(TargetRecord, Visible) == 0x06 && offsetof(TargetRecord, Score) == 0x0C && offsetof(TargetRecord, Distance) == 0x18);
    static_assert(offsetof(TargetRecord, LastSeen) == 0x10 && offsetof(TargetRecord, LastRelevant) == 0x1C);

    struct AIBrain;

    /// One of the ways a brain fires, which Behaviour points at while it fires so.
    ///
    /// @note The part the brain's behaviours share: each one's reset, its vtable's first entry, clears Aim
    ///       (0x189D76 for the bursts, 0x189D3C for single shots).
    struct FiringBehaviour
    {
        Padding<0x48> Unknown0; ///< Unmapped bytes before Brain.
        /// The brain it belongs to.
        GPointer<AIBrain> Brain;
        Padding<0x50 - 0x4C> Unknown4C; ///< Unmapped bytes before Aim.
        /// Where it aims: the sniping behaviour's aiming sets it each frame it aims (0x1A27A5), and its frame
        /// passes it on to 0x1A2E80 (0x1AC096).
        Vector4 Aim;
        Padding<0x70 - 0x60> Unknown60; ///< Unmapped bytes to the end of the shared part.
    };

    static_assert(sizeof(FiringBehaviour) == 0x70 && offsetof(FiringBehaviour, Brain) == 0x48 && offsetof(FiringBehaviour, Aim) == 0x50);

    /// How a brain snipes: it aims at its target, waits a moment and fires once.
    ///
    /// @note Its aiming (0x1A2610) aims a shot at the player at the player's feet, raised by 0.8 of the
    ///       character's +0x2E0, its height as the aiming uses it, and by the shot's entry in the table at 0x2897C4,
    ///       and up to 6 cm aside: 1.3 m lower for the opening shot, a warning at the player's feet, then within
    ///       0.5 m above or below. When its time to fire comes (0x1AC0BD), its frame plays at once the pass-by
    ///       player's "Sniper In" whoosh (0x1AC113), its weapon's sound at its character (0x1AC139, WeaponSound::Fire)
    ///       and an effect (0x1AC16F), with itself in EDI.
    struct SnipingBehaviour
    {
        FiringBehaviour Common;         ///< The part every firing behaviour has.
        Padding<0x88 - 0x70> Unknown70; ///< Unmapped bytes before Shot.
        /// Which shot it aims, the table's index: its start of aiming counts 1 to 6 and round again, and sets 0,
        /// the opening shot, when 10 s have passed since its last shot (0x1A25CC to 0x1A25F5).
        std::uint8_t Shot;
    };

    static_assert(offsetof(SnipingBehaviour, Shot) == 0x88);

    /// Shared destination and leader of a group moving in formation.
    ///
    /// @note 0x1A0061 subtracts the leader's position from the first vector.
    /// When the anchor is the player, 0x1A008F uses the vector at +0x30.
    struct Formation
    {
        Vector4 Target;                 ///< Heading target.
        GPointer<Character> Leader;     ///< Reference point for the formation's heading.
        std::uint32_t Shape;            ///< The two table-based shapes provide four offsets (0x18FDC0).
        Padding<0x30 - 0x18> Unknown18; ///< Fields before the player target.
        Vector4 PlayerTarget;           ///< Anchor point used when following the player.
    };

    /// Per-controller formation assignment rebuilt by 0x18FC10.
    ///
    /// @note 0x18FE73 stores the anchor, offset and formation at +0x1ED0,
    /// +0x1EE0 and +0x1EF0 in the brain. 0x1A176E clears the links.
    struct FormationMember
    {
        GPointer<AIBrain> Brain;        ///< Owning controller.
        std::int32_t Priority;          ///< Requested order in the formation.
        std::int32_t Rank;              ///< Previous assignment, or -1 when unassigned.
        Padding<4> UnknownC;            ///< Alignment before the anchor.
        GPointer<Character> Anchor;     ///< Character the member follows.
        Padding<0x20 - 0x14> Unknown14; ///< Alignment before the local offset.
        Vector4 Offset;                 ///< Position relative to the formation's axes.
        GPointer<Formation> Group;      ///< May outlive an individual anchor.

        /// Calculates a destination in world space for an assigned member.
        /// @note 0x1A0202 passes the member and output on the stack. 0x1A0130
        /// returns the output pointer in EAX and pops both arguments.
        FOUNDRY_API static GFunction<GPointer<Vector4>(GPointer<FormationMember>, GPointer<Vector4>)>::Resolved Destination;
    };

    static_assert(offsetof(Formation, Leader) == 0x10 && offsetof(Formation, PlayerTarget) == 0x30 && sizeof(Formation) == 0x40);
    static_assert(offsetof(FormationMember, Anchor) == 0x10 && offsetof(FormationMember, Offset) == 0x20 && offsetof(FormationMember, Group) == 0x30);

    /// A soldier's navigation request, advanced by the brain's own update.
    ///
    /// @note USA 0x1E5E97 passes the brain's +0x820 to 0x195810, which updates
    ///       the active movement handler when Mode is nonzero. The sidestep at
    ///       0x1B0CAF uses this same object and requests direct movement.
    struct AINavigation
    {
        Vector4 Destination;             ///< World position copied by 0x18D382 on a new request.
        Padding<0x40 - 0x10> Unknown10;  ///< Steering and progress.
        std::uint32_t Mode;              ///< Active handler index, or zero when idle (0x195817).
        Padding<0x310 - 0x44> Unknown44; ///< Movement handlers and path data.
        GPointer<AIBrain> Brain;         ///< Owner whose character supplies the starting position.

        /// Checks a direct step against clearance and ground at the destination.
        ///
        /// @note USA 0x1AF3A0 takes navigation in ECX and a 16-byte aligned destination in ESI.
        ///       It calls 0x1AF220 from the owner's feet, testing a corridor with the soldier's
        ///       diameter (0x1AF304) and probing the floor at the far end (0x1AF38B). Plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<AINavigation>>, InRegister<bjit::guest::Register::ESI, GPointer<const Vector4>>)>::Resolved CanStep;

        /// Requests movement at the soldier's own speed, returning false on rejection.
        ///
        /// @note USA 0x1B0F90 passes CanStep's result on the stack for direct movement,
        ///       navigation in EAX and the same aligned destination in EDI. The call at
        ///       0x1B0FA8 selects the handler at 0x18D735 and returns success in AL. Ret 4.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<AINavigation>>, InRegister<bjit::guest::Register::EDI, GPointer<const Vector4>>, std::uint32_t)>::Resolved Step;
    };

    static_assert(offsetof(AINavigation, Destination) == 0 && offsetof(AINavigation, Mode) == 0x40 && offsetof(AINavigation, Brain) == 0x310 && sizeof(AINavigation) == 0x314);

    /// The AI's brain for one character.
    struct AIBrain
    {
        /// Kind's, for a brain the AI runs.
        static constexpr std::uint32_t Artificial = 1;
        /// Type's: the squad's, Matt, Tom and Cae, and from FirstEnemy the enemies'.
        static constexpr std::uint32_t FirstSquad = 0x1D;
        static constexpr std::uint32_t FirstEnemy = 0x24; ///< First character type in the enemy range.

        Padding<0x10> Unknown0;                ///< Controller header.
        std::array<float, 4> Angles;           ///< Body, torso, aim yaw and pitch in degrees.
        float Speed;                           ///< Displacement rate used for gait selection at 0x17FC50.
        Padding<0x40 - 0x24> Unknown24;        ///< Movement flags.
        std::uint8_t Crouch;                   ///< Lower stance.
        std::uint8_t Fire;                     ///< Primary trigger.
        std::array<std::uint8_t, 2> Secondary; ///< Additional fire requests.
        std::uint8_t Reload;                   ///< Empty primary magazine at 0x1A1114.
        std::uint8_t Action45;                 ///< Additional controller request cleared alongside Reload.
        Padding<4> Unknown46;                  ///< Additional movement actions.
        std::uint8_t Locomotion;               ///< Selects moving animations at 0x17FDF0.
        std::uint8_t Melee;                    ///< Close attack.
        std::uint8_t Throw;                    ///< Grenade request.
        /// Whether this burst can hurt a player.
        /// @note The firing behaviour clears it for blanks at 0x1A2534. The player checks it at 0x1ED9F7.
        std::uint8_t LiveFire;
        Padding<0x60 - 0x4E> Unknown4E; ///< Controller actions.
        Vector4 Move;                   ///< Physical direction.
        Vector4 Direction;              ///< Locomotion direction.
        Padding<4> Unknown80;           ///< Gait data.
        float Rate;                     ///< Animation speed.
        /// Selects animations with ESI pointing to the character reference (0x17E280, plain ret).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<GPointer<Character>>>)>::Resolved Animate;
        /// Updates the selected target from the squad table (0x1AD440, ret 4).
        FOUNDRY_API static GFunction<void(GPointer<GPointer<AIBrain>>)>::Resolved Perceive;
        std::uint8_t InUse;                  ///< Whether the manager has assigned this slot.
        Padding<0x8C - 0x89> Unknown89;      ///< Unmapped bytes before Body.
        GPointer<Character> Body;            ///< Character controlled by this brain.
        std::uint32_t Kind;                  ///< Controller category, Artificial for an AI character.
        Padding<0x160 - 0x94> Unknown94;     ///< Unmapped bytes before Targets.
        std::array<TargetRecord, 3> Targets; ///< Candidates compared by ScoreTargets.
        /// The record in Targets it goes after, or below 0.
        std::int32_t Selected;
        Padding<0x2D0 - 0x284> Unknown284;                            ///< Unmapped bytes before Bursts.
        FiringBehaviour Bursts;                                       ///< Behaviour selected for bursts.
        Padding<0x3A0 - 0x2D0 - sizeof(FiringBehaviour)> Unknown340;  ///< Unmapped bytes before SingleShots.
        FiringBehaviour SingleShots;                                  ///< Behaviour selected for individual shots.
        FiringBehaviour Rocket;                                       ///< Behaviour selected for rocket attacks.
        Padding<0x4A0 - 0x410 - sizeof(FiringBehaviour)> Unknown480;  ///< Unmapped bytes before Sniping.
        SnipingBehaviour Sniping;                                     ///< Behaviour selected for sniping.
        Padding<0x648 - 0x4A0 - sizeof(SnipingBehaviour)> Unknown52C; ///< Unmapped bytes before Behaviour.
        /// How it fires: one of the behaviours above, another of its own, which sweeps, or null while it holds
        /// its fire.
        GPointer<const FiringBehaviour> Behaviour;
        Padding<0x6B0 - 0x64C> Unknown64C; ///< Unmapped bytes before AimYaw.
        /// Requested aim heading in degrees, before smoothing.
        /// @note USA 0x1E5F49 passes this brain's +0x660 to 0x1A0BA0. At 0x1A0CCA the request at
        ///       +0x50 goes into 0x18E500 with Angles[2]. The result replaces Angles[2] at 0x1A0CE4.
        float AimYaw;
        Padding<0x6DD - 0x6B4> Unknown6B4; ///< Unmapped bytes before Trigger.
        /// Set while it pulls the trigger.
        std::uint8_t Trigger;
        Padding<0x820 - 0x6DE> Unknown6DE;                        ///< Unmapped bytes before Navigation.
        AINavigation Navigation;                                  ///< Movement owned by this brain.
        Padding<0xCA8 - 0x820 - sizeof(AINavigation)> UnknownB34; ///< Unmapped bytes before Type.
        /// The character it runs.
        std::uint32_t Type;
        Padding<0xED0 - 0xCAC> UnknownCAC; ///< Unmapped bytes before States.
        /// Its states, outermost first, Depth of them, by the game's table of 74.
        std::array<std::uint32_t, 8> States;
        Padding<0x1390 - 0xEF0> UnknownEF0;                             ///< Unmapped bytes before Depth.
        std::uint32_t Depth;                                            ///< Number of active entries in States.
        Padding<0x1EC0 - 0x1394> Unknown1394;                           ///< Unmapped bytes before Member.
        FormationMember Member;                                         ///< Assignment used by the formation action.
        Padding<0x1F00 - 0x1EC0 - sizeof(FormationMember)> Unknown1EF4; ///< Unmapped bytes before NextFree.
        GPointer<AIBrain> NextFree;                                     ///< Next unused controller when linked into AIManager::Free.
        /// Its index in AIManager::Brains.
        std::uint32_t Index;
        Padding<0x1FD0 - 0x1F08> Unknown1F08; ///< Unmapped bytes before Remove.
        /// Set to take its character out of the level, as the level's scripts do.
        std::uint8_t Remove;
        Padding<0x1FE0 - 0x1FD1> Unknown1FD1; ///< Unmapped bytes to the end of AIBrain.

        /// Clear requests left by the previous Think when a controller takes over.
        /// Preserve orientation, stance and the native weapon's current animation.
        void ClearActions() noexcept
        {
            Trigger = Fire = Reload = Action45 = Melee = Throw = 0;
            Secondary = {};
            Speed = Rate = 0;
            Move = {};
            Direction = {};
            Locomotion = 0;
        }

        /// Installs the controller's subobject tables before its first initialization.
        ///
        /// @note ECX points at the controller as it does in the array constructor (0x14282).
        ///       Returns the same controller in EAX. Plain ret.
        FOUNDRY_API static GFunction<GPointer<AIBrain>(InRegister<bjit::guest::Register::ECX, GPointer<AIBrain>>)>::Resolved Construct;
        /// Initializes the controller's internal links and scheduling number.
        ///
        /// @note 0x1AE8F7 passes one constructed controller from the manager's array. Ret 4.
        FOUNDRY_API static GFunction<void(GPointer<AIBrain>)>::Resolved Initialize;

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
    static_assert(offsetof(AIBrain, Behaviour) == 0x648 && offsetof(AIBrain, AimYaw) == 0x6B0 && offsetof(AIBrain, Trigger) == 0x6DD && offsetof(AIBrain, Type) == 0xCA8 && offsetof(AIBrain, States) == 0xED0);
    static_assert(offsetof(AIBrain, Navigation) == 0x820 && offsetof(AIBrain, Member) == 0x1EC0 && offsetof(AIBrain, NextFree) == 0x1F00);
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

    /// One target slot. The AI resolves IDs by indexing from AIManager::Targets (0x1A7961).
    struct AITarget
    {
        static constexpr std::uint32_t Vacant = 5; ///< Set by the manager reset and character removal.
        std::int32_t ID;                           ///< Stable index from the manager's first target.
        std::uint32_t Kind;                        ///< Zero for a character, one for an object.
        GPointer<Character> Body;                  ///< Valid for character targets only.
    };

    static_assert(sizeof(AITarget) == 12);

    struct NavigationBank;
    struct NavigationLinks;
    struct NavigationRequest;
    struct NavigationNode;

    /// The AI, with a brain for each character it can run at once, the squad's included.
    struct AIManager
    {
        Padding<0x70> Unknown0;            ///< Two navigation banks (0x1B3D2A).
        GPointer<NavigationBank> Selected; ///< Bank used by the regular nearest-node queries (0x18EA8E).
        Padding<0xA40 - 0x74> Unknown74;   ///< Other AI subsystems.
        std::uint32_t ScheduleCount;       ///< Number of participants in the round-robin AI update (0x1B35D9).
        Padding<0xFA4 - 0xA44> UnknownA44; ///< Unmapped bytes before SpawnContext.
        /// Context passed by address to character creation at 0x1B3054.
        std::uint32_t SpawnContext;
        std::uint32_t Occupied;                 ///< Inline target slots in use (0x1880C0).
        std::array<AITarget, 32> Targets;       ///< Indexed directly by the perception and targeting routines.
        Padding<0x1140 - 0x112C> Unknown112C;   ///< Unmapped bytes before Links.
        GPointer<NavigationLinks> Links;        ///< Conditional edges for the current pair (0xB3EFA).
        Padding<0x1158 - 0x1144> Unknown1144;   ///< Queue metadata.
        GPointer<NavigationRequest> Request;    ///< Head of the serialized movement queue (0x187DA6).
        Padding<4> Unknown115C;                 ///< Alignment.
        GPointer<const NavigationNode> Nearest; ///< First field of the movement search (0x1AF5A0).
        Padding<0x2B00 - 0x1164> Unknown1164;   ///< Search scratch and other AI state.
        std::array<AIBrain, 16> Brains;         ///< Slots shared by squad members and enemies.

        Padding<0x22974 - 0x22900> Unknown22900;  ///< Target bookkeeping.
        std::array<GPointer<Character>, 4> Squad; ///< Candidates scanned at 0x1AD440.
        Padding<0x22CC4 - 0x22984> Unknown22984;  ///< AI pools.
        GPointer<GPointer<void>> Behaviours;      ///< Slots searched by 0x1899F0.
        GPointer<std::uint8_t> Used;              ///< One byte per behaviour.
        std::uint32_t Count;                      ///< Behaviour capacity, independent of the free brain list.
        Padding<0x22CDC - 0x22CD0> Unknown22CD0;  ///< Pool tail.
        GPointer<AIBrain> Free;                   ///< Head of the free list consumed at 0x1AF893.

        /// Sends a shot to the hearing of all active brains.
        ///
        /// @note USA 0x1DBE06 supplies the noise class in EAX, manager in ECX, aligned origin in EDI
        ///       and firing character on the stack. Class 11 is silent. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, GPointer<AIManager>>, InRegister<bjit::guest::Register::EDI, GPointer<const Vector4>>, GPointer<Character>)>::Resolved ReportShot;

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

    static_assert(offsetof(AIManager, Selected) == 0x70 && offsetof(AIManager, Links) == 0x1140 && offsetof(AIManager, Request) == 0x1158 && offsetof(AIManager, Nearest) == 0x1160);
    static_assert(offsetof(AIManager, ScheduleCount) == 0xA40 && offsetof(AIManager, SpawnContext) == 0xFA4 && offsetof(AIManager, Brains) == 0x2B00 && offsetof(AIManager, Free) == 0x22CDC);
    static_assert(offsetof(AIBrain, Reload) == 0x44 && offsetof(AIBrain, Locomotion) == 0x4A && offsetof(AIBrain, Melee) == 0x4B && offsetof(AIBrain, Throw) == 0x4C);
    static_assert(offsetof(AIBrain, LiveFire) == 0x4D);
    static_assert(offsetof(AIBrain, Angles) == 0x10 && offsetof(AIBrain, Rate) == 0x84 && offsetof(AIManager, Squad) == 0x22974 && offsetof(AIManager, Behaviours) == 0x22CC4);
}
