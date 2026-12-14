#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's dynamics (USA default.xbe).

namespace black
{
    using foundry::Padding;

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
        Padding<0x50 - 0x44> Unknown44;           ///< Pool limits.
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
        Padding<4> Unknown388;   ///< Word following the step frequency.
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
    };

    static_assert(offsetof(PhysicsWorld, Responses) == 8 && offsetof(PhysicsWorld, PreparedJoints) == 0x10);
    static_assert(offsetof(PhysicsWorld, ActiveJoints) == 0x38 && offsetof(PhysicsWorld, Iterations) == 0x398);
    static_assert(offsetof(PhysicsWorld, ContactCount) == 0x30 && offsetof(PhysicsWorld, Joints) == 0x340);
    static_assert(offsetof(PhysicsWorld, BodyListEnd) == 0x270 && offsetof(PhysicsWorld, FirstBody) == 0x29C);
    static_assert(offsetof(PhysicsWorld, Gravity) == 0x360 && offsetof(PhysicsWorld, Step) == 0x380);
    static_assert(offsetof(PhysicsWorld, RestLimit) == 0x390);

    /// Narrow phase input consumed at 0xA1AB5.
    struct CollisionPairs
    {
        Padding<0x18> Unknown0; ///< Collision work area.
        std::uint32_t Count;    ///< Candidate pairs before contact generation.
    };

    /// Link to the world advanced by the current simulation.
    struct PhysicsAssembly;

    /// Collision pools and registration tables of the level.
    struct PhysicsSolver
    {
        Padding<0x18> Unknown0;                         ///< Unmapped bytes before World.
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

        /// Registers all fixtures. Mode one is fixed and two is initially asleep.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsSolver>>, GPointer<PhysicsAssembly>, std::uint32_t)>::Resolved Attach;
        /// Releases solver resources, leaving the caller's storage intact.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsSolver>>, GPointer<PhysicsAssembly>)>::Resolved Detach;
    };

    static_assert(offsetof(PhysicsSolver, World) == 0x18 && offsetof(PhysicsSolver, Assemblies) == 0x44);
    static_assert(offsetof(PhysicsSolver, Occupied) == 0x60 && offsetof(PhysicsWorld, FreeBodies) == 0x18);

    /// Entry in the level's array of collision proxies.
    ///
    /// @note 0xE0B18 reads the first fixture through Assembly. 0xE0B3F advances by 0x50.
    struct PhysicsRegistration
    {
        Padding<0x34> Unknown0;             ///< Registration and owner.
        GPointer<PhysicsAssembly> Assembly; ///< Rigid bodies belonging to the proxy.
        Padding<4> Unknown38;               ///< Other proxy state.
        std::uint8_t Dynamic;               ///< Retain solver motion at 0xE09B4 instead of overwriting it at 0x1F0AEB.
        Padding<0x50 - 0x3D> Unknown3D;     ///< Remaining status and alignment.
    };

    static_assert(sizeof(PhysicsRegistration) == 0x50 && offsetof(PhysicsRegistration, Dynamic) == 0x3C && offsetof(PhysicsRegistration, Assembly) == 0x34);

    struct Character;

    /// Bone table used by 0xDD6A0 to reconstruct the character's pose.
    struct RagdollSkeleton
    {
        Padding<0x5C> Unknown0; ///< Definition fields preceding the transform count.
        std::uint32_t Count;    ///< Number of mapped entries at 0xDD6B9, including the root.
    };

    static_assert(offsetof(RagdollSkeleton, Count) == 0x5C);

    /// One character transferred from animation to the level's rigid bodies.
    ///
    /// @note 0xDF080 stores the actor and 0xDF0CC clears the initial motion flag.
    ///       0xE0BE0–0xE0C07 walk two slots with a stride of 0x1C.
    struct Ragdoll
    {
        GPointer<Character> Owner;                    ///< Receives the root transform at 0xDDAFF.
        GPointer<GPointer<RagdollSkeleton>> Skeleton; ///< Definition starts with a skeleton pointer at 0xDD6AF.
        Padding<4> Unknown8;                          ///< Unmapped bytes before the assembly.
        GPointer<PhysicsAssembly> Assembly;           ///< Thirteen registered fixtures at 0xE0410.
        Padding<8> Unknown10;                         ///< Initialization and timestamp.
        std::uint8_t Started;                         ///< 0xE0375 sets this before assigning the inherited motion.
        Padding<3> Unknown19;                         ///< Trailing alignment.

        /// Seeds motion once and prepares the body's contact properties.
        ///
        /// @note 0xE0BFB passes this slot in ESI and 0xE0717 returns without stack arguments.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Ragdoll>>)>::Resolved Prepare;
    };

    static_assert(offsetof(Ragdoll, Owner) == 0 && offsetof(Ragdoll, Skeleton) == 4);
    static_assert(sizeof(Ragdoll) == 0x1C && offsetof(Ragdoll, Started) == 0x18 && offsetof(Ragdoll, Assembly) == 0xC);

    /// Entry point for the current simulation.
    struct PhysicsSystem
    {
        GPointer<PhysicsSolver> Active; ///< Solver in use by the level.

        Padding<0x8B00 - 4> Unknown4; ///< Registrations and the impact records.
        /// Number of impacts published to this frame's listeners.
        ///
        /// @note Cleared at 0xE0C5F, incremented at 0xE13EC and consumed at 0x1780BD.
        std::uint32_t ImpactCount;
        Padding<4> Unknown8B04;               ///< Registration cursor.
        std::array<Ragdoll, 2> Ragdolls;      ///< Active and free character slots.
        std::array<std::uint8_t, 2> Occupied; ///< Slot occupancy tested at 0xE0BF0.

        /// Synchronizes the level with the active solver and publishes its impacts.
        ///
        /// @note The world passes its physics system at 0x1F126A. The callee returns with ret 4.
        using Update = void(GPointer<PhysicsSystem>);
        /// Entry enclosing proxy motion, broad phase, integration and event production.
        FOUNDRY_API static GFunction<Update>::Resolved Step;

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

    static_assert(offsetof(PhysicsSystem, ImpactCount) == 0x8B00);
    static_assert(offsetof(PhysicsSystem, Ragdolls) == 0x8B08 && offsetof(PhysicsSystem, Occupied) == 0x8B40);
}
