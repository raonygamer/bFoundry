#include "PhysicsWorld.hpp"

namespace simulation
{
    void PhysicsBody::rescale(float ratio, const Vector4& gravity)
    {
        const float squared = ratio * ratio;
        for (std::size_t axis = 0; axis < Linear.size(); ++axis)
        {
            Linear[axis] *= ratio;
            Angular[axis] *= ratio;
            Motion[axis] *= ratio;
            Impulse[axis] = (Impulse[axis] - gravity[axis]) * ratio + gravity[axis] * squared;
        }
        ImpulseSquared *= squared;
    }

    void PhysicsWorld::rescale(float dt)
    {
        if (Step > 0 && Step != dt)
        {
            const float ratio = dt / Step;
            auto body = FirstBody;
            for (unsigned i = 0; body && static_cast<void*>(body.resolve()) != &BodyListEnd && i < 4096; ++i, body = body->Next)
                body->rescale(ratio, GravityStep);
        }
        Step = dt;
        Rate = 1.f / dt;
        for (std::size_t axis = 0; axis < Gravity.size(); ++axis)
            GravityStep[axis] = Gravity[axis] * dt * dt;
    }
}
