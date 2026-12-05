#pragma once

#include <blackout/Export.hpp>

#include <blackout/game/Address.hpp>

#include <bjit/Memory.hpp>
#include <blackout/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's dynamics (USA default.xbe), as far as the fixes use them.
namespace blackout::fixes::layout
{
    using Vector3 = std::array<float, 3>;
    using Vector4 = std::array<float, 4>;

    struct BLACKOUT_API PhysicsBody
    {
        Padding<0x20> Unknown0;
        // Per step, as is Angular: the world's integration does not divide by the step.
        Vector3 Linear;
        bjit::Pointer32<PhysicsBody> Next;
        Vector3 Angular;
        Padding<0x90 - 0x3C> Unknown3C;
        Vector3 Impulse;
        float ImpulseSquared;
        Vector3 Motion;

        // Moves the body's motion from steps of one length to steps ratio times as long.
        void rescale(float ratio, const Vector4& gravity);
    };

    static_assert(offsetof(PhysicsBody, Linear) == 0x20 && offsetof(PhysicsBody, Next) == 0x2C);
    static_assert(offsetof(PhysicsBody, Impulse) == 0x90 && offsetof(PhysicsBody, Motion) == 0xA0);

    struct BLACKOUT_API PhysicsWorld
    {
        Padding<0x270> Unknown0;
        // Where the list of bodies ends: the last body's Next is the list's own address.
        std::byte BodyListEnd[0x2C];
        bjit::Pointer32<PhysicsBody> FirstBody;
        Padding<0x360 - 0x2A0> Unknown2A0;
        Vector4 Gravity;
        // Gravity over one step.
        Vector4 GravityStep;
        // The seconds of a step, and its inverse.
        float Step;
        float Rate;
        Padding<0x390 - 0x388> Unknown388;
        // The motion under which a body counts toward resting (0x77EDC).
        float RestLimit;

        // Sets the world's step to dt and its bodies' motion to steps of dt.
        void rescale(float dt);
    };

    static_assert(offsetof(PhysicsWorld, BodyListEnd) == 0x270 && offsetof(PhysicsWorld, FirstBody) == 0x29C);
    static_assert(offsetof(PhysicsWorld, Gravity) == 0x360 && offsetof(PhysicsWorld, Step) == 0x380);
    static_assert(offsetof(PhysicsWorld, RestLimit) == 0x390);

    struct PhysicsSolver
    {
        Padding<0x18> Unknown0;
        bjit::Pointer32<PhysicsWorld> World;
    };

    static_assert(offsetof(PhysicsSolver, World) == 0x18);

    struct PhysicsSystem
    {
        static constexpr game::Address Current = { 0x002D45F4 };

        bjit::Pointer32<PhysicsSolver> Active;

        static PhysicsSystem* get()
        {
            const bjit::Address system = bjit::load<bjit::Address>(Current);
            return system ? bjit::toPointer<PhysicsSystem>(system) : nullptr;
        }
    };
}
