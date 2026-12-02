#pragma once
#include <array>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace simulation
{
    using Vector3 = std::array<float, 3>;
    using Vector4 = std::array<float, 4>;

    struct PhysicsBody
    {
        blackout::Padding<0x20> BeforeLinear;
        Vector3 Linear;
        blackout::GPointer<PhysicsBody> Next;
        Vector3 Angular;
        blackout::Padding<0x90 - 0x3C> BeforeImpulse;
        Vector3 Impulse;
        float ImpulseSquared;
        Vector3 Motion;
        void rescale(float ratio, const Vector4& gravity);
    };

    static_assert(offsetof(PhysicsBody, Next) == 0x2C && offsetof(PhysicsBody, Impulse) == 0x90 && offsetof(PhysicsBody, Motion) == 0xA0);

    struct PhysicsWorld
    {
        blackout::Padding<0x270> BeforeBodies;
        blackout::Padding<0x2C> BodyListEnd;
        blackout::GPointer<PhysicsBody> FirstBody;
        blackout::Padding<0x360 - 0x2A0> BeforeGravity;
        Vector4 Gravity, GravityStep;
        float Step, Rate;
        blackout::Padding<8> BeforeLimit;
        float RestLimit;
        void rescale(float dt);
    };

    static_assert(offsetof(PhysicsWorld, BodyListEnd) == 0x270 && offsetof(PhysicsWorld, FirstBody) == 0x29C);
    static_assert(offsetof(PhysicsWorld, Gravity) == 0x360 && offsetof(PhysicsWorld, Step) == 0x380 && offsetof(PhysicsWorld, RestLimit) == 0x390);

    struct Solver
    {
        blackout::Padding<0x18> BeforeWorld;
        blackout::GPointer<PhysicsWorld> World;
    };

    struct PhysicsSystem
    {
        static const blackout::GPointer<blackout::GPointer<PhysicsSystem>> Current;
        blackout::GPointer<Solver> Active;
    };

    inline constexpr blackout::GPointer<blackout::GPointer<PhysicsSystem>> PhysicsSystem::Current{ 0x2D45F4 };
}
