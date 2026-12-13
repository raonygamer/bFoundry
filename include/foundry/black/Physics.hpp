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

    /// One linked body with movement expressed per solver step.
    struct FOUNDRY_API PhysicsBody
    {
        Vector4 Orientation; ///< Quaternion used to rotate a joint frame at 0x7863C.
        Vector3 Position;    ///< World origin used to compute contact offsets at 0x7B00D.
        std::uint32_t ID;    ///< Body identifier in the current world.
        /// Per step, as is Angular: the world's integration does not divide by the step.
        Vector3 Linear;
        GPointer<PhysicsBody> Next;     ///< Next body or the world's BodyListEnd sentinel.
        Vector3 Angular;                ///< Rotation per solver step.
        Padding<0x8C - 0x3C> Unknown3C; ///< Inertia and material data.
        std::uint32_t Flags;            ///< Bit 2 includes the body in joint solving at 0x77593.
        Vector3 Impulse;                ///< Change of motion including one step of gravity.
        float ImpulseSquared;           ///< Squared magnitude scaled by the square of the step ratio.
        Vector3 Motion;                 ///< Per-step movement carried over by the integrator.

        /// Adapts movement to a different step length, scaling gravity with its square.
        ///
        /// @param ratio New step length divided by the previous one.
        /// @param gravity Previous step's gravity contribution already included in Impulse.
        void Rescale(float ratio, const Vector4& gravity);
    };

    static_assert(offsetof(PhysicsBody, Linear) == 0x20 && offsetof(PhysicsBody, Next) == 0x2C);
    static_assert(offsetof(PhysicsBody, Impulse) == 0x90 && offsetof(PhysicsBody, Motion) == 0xA0);

    /// One contact before the solver converts its points to body-relative coordinates at 0x7AFE0.
    struct PhysicsContact
    {
        Vector3 PointA;                  ///< World point on the first body.
        GPointer<PhysicsBody> A;         ///< Body stored at 0xA0F82.
        Vector3 PointB;                  ///< World point on the second body.
        GPointer<PhysicsBody> B;         ///< Body stored at 0xA0F85.
        Vector3 Normal;                  ///< First axis of the contact basis.
        Padding<0x50 - 0x2C> Unknown2C;  ///< Tangents and material coefficients.
        Vector3 Relative;                ///< Relative motion of the two points at 0xA0FDE.
        Padding<0x100 - 0x5C> Unknown5C; ///< Remaining constraint work area.
    };

    static_assert(sizeof(PhysicsContact) == 0x100 && offsetof(PhysicsContact, Relative) == 0x50);

    /// Links read by the joint builder at 0x77581 and 0x775AD.
    struct PhysicsJoint
    {
        GPointer<PhysicsJoint> Next;     ///< Next link or the world's joint list sentinel.
        GPointer<PhysicsJoint> Previous; ///< Preceding link.
        GPointer<PhysicsBody> A;         ///< First constrained body.
        GPointer<PhysicsBody> B;         ///< Second constrained body.
    };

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
        Padding<4> Unknown3C;                     ///< Counter reset by the joint builder.
        std::uint32_t ContactCapacity;            ///< Upper bound checked at 0xA0EFE.
        Padding<0x50 - 0x44> Unknown44;           ///< Pool limits.
        std::uint32_t JointCount;                 ///< Linked joint count read by 0x77563.
        Padding<0x270 - 0x54> Unknown54;          ///< Before the body list.
        /// Where the list of bodies ends: the last body's Next is the list's own address.
        std::array<std::byte, 0x2C> BodyListEnd;
        GPointer<PhysicsBody> FirstBody;   ///< Start of the chain ending at BodyListEnd.
        Padding<0x340 - 0x2A0> Unknown2A0; ///< Other intrusive lists.
        PhysicsJoint Joints;               ///< Intrusive list sentinel at 0x77577.
        Padding<0x360 - 0x350> Unknown350; ///< Unmapped bytes before Gravity.
        Vector4 Gravity;                   ///< Acceleration before integration over a step.
        /// Gravity over one step.
        Vector4 GravityStep;
        /// The seconds of a step, and its inverse.
        float Step;
        float Rate;                        ///< Number of solver steps per second.
        Padding<0x390 - 0x388> Unknown388; ///< Unmapped bytes before RestLimit.
        /// Threshold for counting a body toward rest.
        ///
        /// @note The rest test compares motion against it at 0x77ED7, then loads the previous value at 0x77EDC.
        float RestLimit;
        Padding<4> Unknown394;    ///< Storage before solver parameters.
        std::uint32_t Iterations; ///< Number of passes loaded at 0x76F3E.

        /// Each solve takes the world in ECX and returns to the common integration path.
        using Solve = void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsWorld>>);
        static GFunction<Solve>::Resolved SolveContacts; ///< Contact rows only.
        static GFunction<Solve>::Resolved SolveJoints;   ///< Joint rows only.
        static GFunction<Solve>::Resolved SolveCombined; ///< Contacts then joints on every pass.

        /// Updates step length, rate and gravity, rescaling up to 4096 bodies if the previous step was positive
        /// and changed.
        ///
        /// @param dt New step duration in seconds, strictly positive.
        void Rescale(float dt);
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

    /// Entry point for the current simulation.
    struct PhysicsSystem
    {
        GPointer<PhysicsSolver> Active; ///< Solver in use by the level.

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
}
