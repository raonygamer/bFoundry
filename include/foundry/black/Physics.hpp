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
        Padding<0x20> Unknown0; ///< Unmapped bytes before Linear.
        /// Per step, as is Angular: the world's integration does not divide by the step.
        Vector3 Linear;
        GPointer<PhysicsBody> Next;     ///< Next body or the world's BodyListEnd sentinel.
        Vector3 Angular;                ///< Rotation per solver step.
        Padding<0x90 - 0x3C> Unknown3C; ///< Unmapped bytes before Impulse.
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

    /// Linked bodies, integration interval and sleep threshold of a solver.
    struct FOUNDRY_API PhysicsWorld
    {
        Padding<0x270> Unknown0; ///< Unmapped bytes before BodyListEnd.
        /// Where the list of bodies ends: the last body's Next is the list's own address.
        std::array<std::byte, 0x2C> BodyListEnd;
        GPointer<PhysicsBody> FirstBody;   ///< Start of the chain ending at BodyListEnd.
        Padding<0x360 - 0x2A0> Unknown2A0; ///< Unmapped bytes before Gravity.
        Vector4 Gravity;                   ///< Acceleration before integration over a step.
        /// Gravity over one step.
        Vector4 GravityStep;
        /// The seconds of a step, and its inverse.
        float Step;
        float Rate;                        ///< Number of solver steps per second.
        Padding<0x390 - 0x388> Unknown388; ///< Unmapped bytes before RestLimit.
        /// Threshold for counting a body toward rest.
        ///
        /// @note The rest test compares motion against it at 0x77EDC.
        float RestLimit;

        /// Updates step length, rate and gravity, rescaling up to 4096 bodies if the previous step was positive
        /// and changed.
        ///
        /// @param dt New step duration in seconds, strictly positive.
        void Rescale(float dt);
    };

    static_assert(offsetof(PhysicsWorld, BodyListEnd) == 0x270 && offsetof(PhysicsWorld, FirstBody) == 0x29C);
    static_assert(offsetof(PhysicsWorld, Gravity) == 0x360 && offsetof(PhysicsWorld, Step) == 0x380);
    static_assert(offsetof(PhysicsWorld, RestLimit) == 0x390);

    /// Link to the world advanced by the current simulation.
    struct PhysicsSolver
    {
        Padding<0x18> Unknown0;       ///< Unmapped bytes before World.
        GPointer<PhysicsWorld> World; ///< World containing the solver's active bodies.
    };

    static_assert(offsetof(PhysicsSolver, World) == 0x18);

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
