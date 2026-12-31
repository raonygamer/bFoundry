#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/black/UnitProp.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

/// @file
/// BLACK's dynamics (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// A position or size on the screen.
    using Vector2 = std::array<float, 2>;
    /// Spatial components of motion in the solver.
    using Vector3 = std::array<float, 3>;
    /// Three spatial components and the fourth word kept with the world's gravity.
    using Vector4 = std::array<float, 4>;

    /// Local properties read through the body at +0x5C by the integration pass.
    ///
    /// @note 0x77A68–0x77D82 rotate the principal moments into world space.
    ///       0x77D85–0x77ED7 apply the two damping coefficients and speed limits.
    struct BodyProperties
    {
        Vector3 InverseInertia; ///< Reciprocal principal moments in the body frame.
        Padding<4> UnknownC;    ///< Fourth word of the principal axes.
        float InverseMass;      ///< Copied to the world tensor at 0x77D8E.
        float AngularWeight;    ///< Scales rotation in the test for rest.
        float LinearLimit;      ///< Translation limit per console step.
        float AngularLimit;     ///< Rotation limit per console step.
        float LinearDamping;    ///< Fraction of translation lost per console step.
        float AngularDamping;   ///< Fraction of rotation lost per console step.
    };

    static_assert(sizeof(BodyProperties) == 0x28 && offsetof(BodyProperties, InverseMass) == 0x10);

    /// World that supplies gravity and owns each active body.
    struct PhysicsWorld;

    /// One linked body with movement expressed per solver step.
    struct FOUNDRY_API PhysicsBody
    {
        Vector4 Orientation; ///< Quaternion used to rotate a joint frame at 0x7863C.
        Vector3 Position;    ///< World origin used to compute contact offsets at 0x7B00D.
        std::uint32_t ID;    ///< Body identifier in the current world.
        /// Per step, as is Angular: the world's integration does not divide by the step.
        Vector3 Linear;
        GPointer<PhysicsBody> Next;          ///< Next body or the world's BodyListEnd sentinel.
        Vector3 Angular;                     ///< Rotation per solver step.
        Padding<4> Unknown3C;                ///< Fourth word preserved by the angular store at 0x77F31.
        Vector3 AxisX;                       ///< Rotated first local axis.
        GPointer<PhysicsWorld> World;        ///< Owner of the response pool at 0x77920.
        Vector3 AxisY;                       ///< Rotated second local axis.
        GPointer<BodyProperties> Properties; ///< Mass and motion coefficients.
        Vector3 AxisZ;                       ///< Rotated third local axis.
        Padding<4> Unknown6C;                ///< Word following the third axis.
        Vector3 InverseInertiaX;             ///< XX, XY and XZ entries of the symmetric world tensor.
        float InverseMass;                   ///< Reciprocal mass carried beside the tensor.
        Vector3 InverseInertiaTail;          ///< Remaining entries in title order, ZZ, YY and YZ.
        std::uint32_t Flags;                 ///< Bit 2 includes the body in joint solving at 0x77593.
        Vector3 Impulse;                     ///< Change of motion including one step of gravity.
        float ImpulseSquared;                ///< Previous weighted squared motion sample compared at 0x77EE4.
        Vector3 Motion;                      ///< Angular increment consumed by integration.
        std::uint32_t RestCount;             ///< Eligible steps accumulated below the motion threshold.

        /// Adapts movement to a different step length, scaling gravity with its square.
        ///
        /// @param ratio New step length divided by the previous one.
        /// @param gravity Previous step's gravity contribution already included in Impulse.
        void Rescale(float ratio, const Vector4& gravity);

        /// Make pending translation visible to collision detection and consume it exactly once.
        void PredictMotion() noexcept;
    };

    static_assert(offsetof(PhysicsBody, Linear) == 0x20 && offsetof(PhysicsBody, Next) == 0x2C);
    static_assert(offsetof(PhysicsBody, World) == 0x4C && offsetof(PhysicsBody, Properties) == 0x5C);
    static_assert(offsetof(PhysicsBody, InverseInertiaX) == 0x70 && offsetof(PhysicsBody, InverseInertiaTail) == 0x80);
    static_assert(sizeof(PhysicsBody) == 0xB0 && offsetof(PhysicsBody, RestCount) == 0xAC);
    static_assert(offsetof(PhysicsBody, Impulse) == 0x90 && offsetof(PhysicsBody, Motion) == 0xA0);

    /// One contact before the solver converts its points to body-relative coordinates at 0x7AFE0.
    struct PhysicsContact
    {
        Vector3 PointA;                  ///< World point on the first body.
        GPointer<PhysicsBody> A;         ///< Body stored at 0xA0F82.
        Vector3 PointB;                  ///< World point on the second body.
        GPointer<PhysicsBody> B;         ///< Body stored at 0xA0F85.
        Vector3 Normal;                  ///< First axis of the contact basis.
        float Restitution;               ///< Scales relative motion before projection at 0x7B0F2.
        Vector3 Tangent;                 ///< First tangential direction written at 0xA1108.
        float StaticFriction;            ///< Sticking threshold written at 0xA1127.
        Vector3 Bitangent;               ///< Second tangential direction written at 0xA110C.
        float SlidingFriction;           ///< Sliding coefficient written at 0xA1131.
        Vector3 Relative;                ///< Relative motion of the two points at 0xA0FDE.
        std::uint32_t Tag;               ///< Word copied into the normal's fourth lane, zero at 0xA1140.
        Padding<0x100 - 0x60> Unknown60; ///< Remaining constraint work area.
    };

    static_assert(offsetof(PhysicsContact, Restitution) == 0x2C && offsetof(PhysicsContact, StaticFriction) == 0x3C);
    static_assert(offsetof(PhysicsContact, SlidingFriction) == 0x4C && offsetof(PhysicsContact, Tag) == 0x5C);
    static_assert(sizeof(PhysicsContact) == 0x100 && offsetof(PhysicsContact, Relative) == 0x50);

    /// Local transforms used at 0x7860B. The linear basis follows the second body.
    struct JointFrames
    {
        Vector4 Linear;       ///< Local quaternion multiplied at 0x7878B.
        Vector4 OrientationA; ///< First angular frame.
        Vector4 OffsetA;      ///< First body-relative lever rotated at 0x78947.
        Vector4 OrientationB; ///< Second angular frame.
        Vector4 OffsetB;      ///< Second body-relative lever rotated at 0x78A56.
    };

    static_assert(sizeof(JointFrames) == 0x50 && offsetof(JointFrames, OffsetB) == 0x40);

    /// Parameters shared by the linear, swing and twist limits of a joint.
    ///
    /// @note The two linear ranges intersect at 0x78D5E. The swing dispatch at 0x78E77
    ///       and the twist test at 0x79045 independently select the angular coordinates.
    struct JointLimits
    {
        Vector4 Motion;       ///< Half width about the predicted anchor separation.
        Vector4 Separation;   ///< Half width about the incoming relative motion.
        float TwistStep;      ///< Limit for the primary angular coordinate.
        float SwingStep;      ///< Limit for both secondary coordinates.
        Padding<8> Unknown28; ///< Words preceding the angular thresholds.
        float SwingCosine;    ///< Threshold for the first relative basis column.
        float TwistCosine;    ///< Threshold for the sum of the other diagonal terms.
        std::uint32_t Swing;  ///< Swing branch selected at 0x78E6B.
        std::uint32_t Twist;  ///< Twist branch selected at 0x79045.
    };

    static_assert(sizeof(JointLimits) == 0x40 && offsetof(JointLimits, Swing) == 0x38);
    static_assert(offsetof(JointLimits, TwistStep) == 0x20 && offsetof(JointLimits, SwingCosine) == 0x30);

    /// Links read by the joint builder at 0x77581 and 0x775AD.
    struct PhysicsJoint
    {
        GPointer<PhysicsJoint> Next;     ///< Next link or the world's joint list sentinel.
        GPointer<PhysicsJoint> Previous; ///< Preceding link.
        GPointer<PhysicsBody> A;         ///< First constrained body.
        GPointer<PhysicsBody> B;         ///< Second constrained body.
        GPointer<JointFrames> Frames;    ///< Local frames read at 0x7860B.
        GPointer<JointLimits> Limits;    ///< Parameters read at 0x78612.
        Padding<4> Unknown18;            ///< Reserved by the title.
        std::uint32_t Flags;             ///< Shifted into the prepared row at 0x795B5.
    };

    static_assert(sizeof(PhysicsJoint) == 0x20 && offsetof(PhysicsJoint, Flags) == 0x1C);
    static_assert(offsetof(PhysicsJoint, A) == 8 && offsetof(PhysicsJoint, B) == 12);

    /// Constraint storage declared in Constraints.hpp.
    struct BodyResponse;
    struct JointConstraint;

    /// Linked bodies, integration interval and sleep threshold of a solver.
    struct FOUNDRY_API PhysicsWorld
    {
        GPointer<PhysicsBody> Fixed;              ///< Body shared by stationary surfaces.
        Padding<4> Unknown4;                      ///< Storage preceding the response pool.
        GPointer<BodyResponse> Responses;         ///< Body-indexed accumulators used at 0x76F2F.
        GPointer<PhysicsContact> Contacts;        ///< Constraint table stepped by 0x100 at 0x775DD.
        GPointer<JointConstraint> PreparedJoints; ///< Dense active rows built at 0x77573.
        std::uint32_t PostFlags;                  ///< Enables joint and contact processing at 0x7569D.
        std::uint32_t FreeBodies;                 ///< Remaining rigid bodies at 0x75A79.
        Padding<8> Unknown1C;                     ///< Pool configuration.
        std::uint32_t BodyCount;                  ///< Active body count checked by 0x75643.
        std::uint32_t ContactStride;              ///< Allocation stride read by the contact writer at 0xA0F07.
        std::uint32_t JointStride;                ///< Generated joint constraint size.
        std::uint32_t ContactCount;               ///< Count emitted by narrow phase at 0xA0F16.
        std::uint32_t ContactResults;             ///< Collision records consumed at 0xE0C6A.
        std::uint32_t ActiveJoints;               ///< Prepared rows dispatched at 0x7566A.
        std::uint32_t JointCounter;               ///< Secondary counter cleared with ActiveJoints at 0x7756A.
        std::uint32_t ContactCapacity;            ///< Upper bound checked at 0xA0EFE.
        Padding<4> Unknown44;                     ///< Pool configuration.
        std::uint32_t BodyCapacity;               ///< Size of the free list at construction (0x75906).
        std::uint32_t JointCapacity;              ///< Joint storage at 0x759F4.
        std::uint32_t JointCount;                 ///< Linked joint count read by 0x77563.
        Padding<0x270 - 0x54> Unknown54;          ///< Before the body list.
        /// Where the list of bodies ends: the last body's Next is the list's own address.
        std::array<std::byte, 0x2C> BodyListEnd;
        GPointer<PhysicsBody> FirstBody;   ///< Start of the chain ending at BodyListEnd.
        Padding<0x340 - 0x2A0> Unknown2A0; ///< Other intrusive lists.
        PhysicsJoint Joints;               ///< Intrusive list sentinel at 0x77577.
        Vector4 Gravity;                   ///< Acceleration before integration over a step.
        /// Gravity over one step.
        Vector4 GravityStep;
        /// The seconds of a step, and its inverse.
        float Step;
        float Rate;              ///< Number of solver steps per second.
        float ContactMargin;     ///< Collision margin set at 0xDF92D.
        std::uint32_t RestSteps; ///< Maximum steps toward rest at 0x77EEF.
        /// Threshold for counting a body toward rest.
        ///
        /// @note The rest test compares motion against it at 0x77ED7, then loads the previous value at 0x77EDC.
        float RestLimit;
        Padding<4> Unknown394;    ///< Storage before solver parameters.
        std::uint32_t Iterations; ///< Number of passes loaded at 0x76F3E.

        /// The constraint and integration passes all take the world in ECX.
        using Solve = void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsWorld>>);
        static GFunction<Solve>::Resolved PrepareJoints;   ///< Packs the active links into the joint pool.
        static GFunction<Solve>::Resolved PrepareContacts; ///< Converts raw contacts to rows in place.
        static GFunction<Solve>::Resolved Integrate;       ///< Advances the entire active body list.
        static GFunction<Solve>::Resolved SolveContacts;   ///< Contact rows only.
        static GFunction<Solve>::Resolved SolveJoints;     ///< Joint rows only.
        static GFunction<Solve>::Resolved SolveCombined;   ///< Contacts then joints on every pass.

        /// @param dt New positive duration for a step without motion prediction.
        void Rescale(float dt);

        /// Rescales the active bodies, then updates step length, rate and gravity.
        ///
        /// @param dt New step duration in seconds, strictly positive.
        /// @param predict Include pending translation before the title builds fixture bounds.
        void Rescale(float dt, bool predict);
    };

    static_assert(offsetof(PhysicsWorld, Responses) == 8 && offsetof(PhysicsWorld, PreparedJoints) == 0x10);
    static_assert(offsetof(PhysicsWorld, ActiveJoints) == 0x38 && offsetof(PhysicsWorld, Iterations) == 0x398);
    static_assert(offsetof(PhysicsWorld, ContactCount) == 0x30 && offsetof(PhysicsWorld, Joints) == 0x340);
    static_assert(offsetof(PhysicsWorld, BodyListEnd) == 0x270 && offsetof(PhysicsWorld, FirstBody) == 0x29C);
    static_assert(offsetof(PhysicsWorld, Gravity) == 0x360 && offsetof(PhysicsWorld, Step) == 0x380);
    static_assert(offsetof(PhysicsWorld, ContactMargin) == 0x388 && offsetof(PhysicsWorld, RestLimit) == 0x390);
    static_assert(offsetof(PhysicsWorld, BodyCapacity) == 0x48 && offsetof(PhysicsWorld, JointCapacity) == 0x4C);

    /// Narrow phase input consumed at 0xA1AB5.
    struct CollisionPairs
    {
        Padding<0x18> Unknown0; ///< Collision work area.
        std::uint32_t Count;    ///< Candidate pairs before contact generation.
    };

    /// Link to the world advanced by the current simulation.
    struct PhysicsAssembly;

    /// Symmetric assembly contact exclusions in the level solver.
    /// @note USA 0x7D74C tests the bit at min(a,b) * Columns + max(a,b).
    ///       The retail table has 14 rows and columns, stored in seven words.
    struct CollisionLayers
    {
        static constexpr std::uint32_t Count = 14;                     ///< Layers in the retail solver.
        std::uint32_t Rows;                                            ///< Number of layers.
        std::uint32_t Columns;                                         ///< Stride in bits.
        std::uint32_t Words;                                           ///< Length of the mask.
        std::array<std::uint32_t, (Count * Count + 31) / 32> Excluded; ///< Set bits skip the narrow phase.

        /// @param a First assembly's layer.
        /// @param b Second assembly's layer.
        /// @param exclude Whether the solver should skip this pair.
        /// @return Previous exclusion, or no value for an unknown table layout or layer.
        constexpr std::optional<bool> SetExcluded(std::uint32_t a, std::uint32_t b, bool exclude) noexcept
        {
            if (Rows != Count || Columns != Count || Words != Excluded.size() || a >= Count || b >= Count)
                return {};
            const auto index = a < b ? a * Columns + b : b * Columns + a;
            auto& word = Excluded[index / 32];
            const auto bit = 1u << (index % 32);
            const bool previous = (word & bit) != 0;
            if (previous != exclude)
                word ^= bit;
            return previous;
        }
    };

    static_assert(offsetof(CollisionLayers, Excluded) == 0xC && sizeof(CollisionLayers) == 0x28);

    /// Parameters passed to both solver allocation queries at 0xDF71F and 0xDF7BE.
    struct PhysicsLimits
    {
        std::array<Vector4, 2> Bounds; ///< Spatial limits calculated by 0x7CE70.
        float Scale;                   ///< Unit conversion used for the collision margin.
        std::uint32_t Assemblies;      ///< Bits in the table initialized at 0x7D15D.
        std::uint32_t Fixtures;        ///< Bounds processed by the broad phase.
        std::uint32_t Pairs;           ///< Candidate pairs for the narrow phase.
        std::uint32_t Bodies;          ///< Both the response pool and its parallel rigid bodies.
        std::uint32_t Joints;          ///< Constraints on articulated bodies.
        std::uint32_t Contacts;        ///< Manifold points before and after preparation.

        /// Original limits initialized at 0x21518B.
        FOUNDRY_API static GPointer<const PhysicsLimits>::Resolved Defaults;
    };

    static_assert(offsetof(PhysicsLimits, Assemblies) == 0x24 && offsetof(PhysicsLimits, Contacts) == 0x38);

    /// Size query output copied by 0xDF724 and 0xDF7C3.
    struct PhysicsSize
    {
        std::uint32_t Bytes;     ///< Required storage.
        std::uint32_t Alignment; ///< Alignment of the first byte.
        Padding<8> Unknown8;     ///< Unused fields set to zero.
    };

    /// Storage passed to the constructors at 0xDF7AD and 0xDF84C.
    struct PhysicsBuffer
    {
        GPointer<void> Data;  ///< Aligned allocation.
        std::uint32_t Offset; ///< Zero for a new buffer.
    };

    static_assert(sizeof(PhysicsSize) == 0x10 && sizeof(PhysicsBuffer) == 8);

    /// Collision pools and registration tables of the level.
    struct PhysicsSolver
    {
        float Scale;                                    ///< Unit conversion copied from PhysicsLimits.
        std::uint32_t Flags;                            ///< Solver flags set by 0xDF921.
        Padding<0x18 - 8> Unknown8;                     ///< Auxiliary state.
        GPointer<PhysicsWorld> World;                   ///< World containing the solver's active bodies.
        GPointer<CollisionPairs> Pairs;                 ///< Context passed to the contact builder at 0x7DAE7.
        std::uint32_t AssemblyCapacity;                 ///< Registration limit.
        Padding<4> Unknown24;                           ///< Pair capacity.
        std::uint32_t FixtureCapacity;                  ///< Maximum number of registered fixtures.
        Padding<4> Unknown2C;                           ///< Other pool limits.
        std::uint32_t AssemblyCount;                    ///< Live registrations, updated at 0x7C5A6.
        std::uint32_t FixtureCount;                     ///< Live fixtures.
        Padding<0x44 - 0x38> Unknown38;                 ///< Broad phase.
        GPointer<GPointer<PhysicsAssembly>> Assemblies; ///< Sparse table at 0x7C594.
        Padding<0x60 - 0x48> Unknown48;                 ///< Other solver tables.
        GPointer<std::uint32_t> Occupied;               ///< One bit per assembly, cleared at 0x7D644.
        Padding<0xD8 - 0x64> Unknown64;                 ///< Contact and broad phase state.
        GPointer<CollisionLayers> Layers;               ///< Optional rejection mask at USA 0x7D725.

        /// Both constructors use caller-owned scratch for their size results.
        using Measure = GPointer<PhysicsSize>(GPointer<PhysicsSize>, GPointer<const PhysicsLimits>);
        /// Size of registration tables, broad phase and world.
        FOUNDRY_API static GFunction<Measure>::Resolved MeasureSolver;
        /// Size of candidate pairs, contact and constraint storage.
        FOUNDRY_API static GFunction<Measure>::Resolved MeasurePairs;
        /// Initializes a world and its free lists inside a new buffer.
        FOUNDRY_API static GFunction<GPointer<PhysicsSolver>(GPointer<PhysicsBuffer>, GPointer<const PhysicsLimits>)>::Resolved Construct;
        /// Initializes the second buffer before binding it to the world.
        FOUNDRY_API static GFunction<GPointer<void>(GPointer<PhysicsBuffer>, GPointer<const PhysicsLimits>)>::Resolved ConstructPairs;
        /// Supplies the contact table and pair context at 0xDF857.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsSolver>>, GPointer<void>)>::Resolved BindPairs;
        /// Registers all fixtures. Mode one is fixed and two is initially asleep.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsSolver>>, GPointer<PhysicsAssembly>, std::uint32_t)>::Resolved Attach;
        /// Releases solver resources, leaving the caller's storage intact.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsSolver>>, GPointer<PhysicsAssembly>)>::Resolved Detach;
    };

    static_assert(offsetof(PhysicsSolver, World) == 0x18 && offsetof(PhysicsSolver, Assemblies) == 0x44);
    static_assert(offsetof(PhysicsSolver, Layers) == 0xD8);
    static_assert(offsetof(PhysicsSolver, Occupied) == 0x60 && offsetof(PhysicsWorld, FreeBodies) == 0x18);

    struct Character;

    /// One character's registration in the collision world. Created by 0xDF120,
    /// updated on both sides of the solver at 0xE0B5E and 0xE0C4B.
    struct CharacterCollider
    {
        Padding<0x30> Unknown0;             ///< Contact data.
        GPointer<Character> Owner;          ///< Cleared by 0xDBC4E after detaching the assembly.
        GPointer<PhysicsAssembly> Assembly; ///< Registration with one inline fixture (0xDF5E5).
        Padding<4> Unknown38;               ///< Parameter copied from the world during attachment.
        std::uint8_t Dynamic;               ///< Zero keeps the driven body awake at 0xE0BB0.
        Padding<0x50 - 0x3D> Unknown3D;     ///< Contact flags and trailing state.
    };

    static_assert(offsetof(CharacterCollider, Owner) == 0x30 && offsetof(CharacterCollider, Assembly) == 0x34);
    static_assert(offsetof(CharacterCollider, Dynamic) == 0x3C && sizeof(CharacterCollider) == 0x50);

    struct PhysicsDefinition;

    /// Compound props in a bank can share a single static body at 0xDC42C.
    struct PhysicsGroup
    {
        GPointer<void> Members;                 ///< Array of eight-byte entries at 0xDECAB.
        GPointer<PhysicsDefinition> Definition; ///< Assembly description created at 0xDED19.
        GPointer<PhysicsAssembly> Assembly;     ///< Shared body created at 0xDEE4F.
        std::uint16_t Capacity;                 ///< Maximum number of members.
        std::uint16_t Count;                    ///< Reset at 0x1D36A3 on each new unit.

        /// Constructs the group using the selected level arena, ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<PhysicsGroup>>, std::uint32_t)>::Resolved Construct;
    };

    static_assert(sizeof(PhysicsGroup) == 0x10 && offsetof(PhysicsGroup, Count) == 0xE);

    /// Entry point for the current simulation.
    struct PhysicsSystem
    {
        GPointer<PhysicsSolver> Active;                                 ///< Solver in use by the level.
        GPointer<PhysicsDefinition> MeshDefinition;                     ///< Shared description passed to the mesh constructor.
        std::array<std::array<GPointer<PhysicsAssembly>, 2>, 4> Meshes; ///< Four pairs at 0xDC3B8.
        std::array<PhysicsGroup, 2> Groups;                             ///< Shared compound bodies, one per streaming bank.
        Padding<0x50 - 0x48> Unknown48;                                 ///< Collider alignment.
        std::array<PropCollider, 110> Props;                            ///< Single-body prop registrations, 0xDF530.
        std::array<std::uint8_t, 110> PropUsed;                         ///< Occupancy scanned at 0xDC2B1.
        Padding<0x2320 - 0x231E> Unknown231E;                           ///< Collider alignment.
        std::array<CharacterCollider, 20> Characters;                   ///< Character registrations scanned by 0xDBBE8.
        std::array<std::uint8_t, 20> Used;                              ///< Parallel occupancy flags tested at 0xDF410.

        /// Parallel body ownership table cleared at 0xDD371, read at 0xE0CCB and 0xE0CF4.
        using OwnerTable = std::array<GPointer<void>, 166>;
        /// Static owners indexed by the offset of a body from the start of the pool.
        FOUNDRY_API static GPointer<OwnerTable>::Resolved BodyOwners;
        /// Resets the physics system before activation of the first unit, 0x1EDE37.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<PhysicsSystem>>)>::Resolved BeginMission;
        /// Registers a driven character body at 0xDF437, returning success in AL.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<PhysicsSystem>>, GPointer<Character>)>::Resolved RegisterCharacter;
        /// Looks up a character or prop collider by its body's offset from the world pool.
        FOUNDRY_API static GFunction<GPointer<void>(InRegister<bjit::guest::Register::EAX, GPointer<PhysicsSystem>>, InRegister<bjit::guest::Register::ECX, GPointer<PhysicsBody>>)>::Resolved FindCollider;
        /// Unlinks an individual prop before removing it from the world.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<PhysicsSystem>>, GPointer<PropCollider>)>::Resolved RemoveProp;
        /// Unlinks an individual character before reusing its record.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<PhysicsSystem>>, GPointer<CharacterCollider>)>::Resolved RemoveCharacter;

        /// Guest cell holding the physics system.
        FOUNDRY_API static GPointer<GPointer<PhysicsSystem>>::Resolved Current;

        /// Reads the resolved physics cell.
        ///
        /// @return The game's physics system, or null if absent.
        static PhysicsSystem* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(PhysicsSystem, Meshes) == 8 && offsetof(PhysicsSystem, Groups) == 0x28);
    static_assert(offsetof(PhysicsSystem, Props) == 0x50 && offsetof(PhysicsSystem, PropUsed) == 0x22B0);
    static_assert(offsetof(PhysicsSystem, Characters) == 0x2320 && offsetof(PhysicsSystem, Used) == 0x2960);
}
