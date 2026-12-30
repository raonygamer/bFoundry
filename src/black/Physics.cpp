#include <foundry/black/Physics.hpp>

#include <bjit/guest/Memory.hpp>

namespace black
{
    void PhysicsBody::Rescale(float ratio, const Vector4& gravity)
    {
        const float squared = ratio * ratio;
        for (std::size_t axis = 0; axis < Linear.size(); axis++)
        {
            Linear[axis] *= ratio;
            Angular[axis] *= ratio;
            Motion[axis] *= ratio;
            // The impulse holds a step of gravity, which goes with the step's square.
            Impulse[axis] = (Impulse[axis] - gravity[axis]) * ratio + gravity[axis] * squared;
        }
        ImpulseSquared *= squared;
    }

    void PhysicsBody::PredictMotion() noexcept
    {
        for (std::size_t axis = 0; axis < Linear.size(); ++axis)
            Linear[axis] += Impulse[axis];
        Impulse = {};
    }

    void PhysicsWorld::Rescale(float dt)
    {
        Rescale(dt, false);
    }

    void PhysicsWorld::Rescale(float dt, bool predict)
    {
        const bool changed = Step > 0.f && Step != dt;
        if (changed || predict)
        {
            const float ratio = changed ? dt / Step : 1.f;
            const GPointer<PhysicsBody> end(bjit::guest::ToAddress(BodyListEnd.data()));
            GPointer<PhysicsBody> body = FirstBody;
            // A live world's list cannot contain more bodies than the pool holds.
            for (std::uint32_t i = 0; body && body != end && i < BodyCapacity; i++, body = body->Next)
            {
                if (changed)
                    body->Rescale(ratio, GravityStep);
                if (predict)
                    body->PredictMotion();
            }
        }
        Step = dt;
        Rate = 1.f / dt;
        for (std::size_t axis = 0; axis < Gravity.size(); axis++)
        {
            GravityStep[axis] = Gravity[axis] * dt * dt;
        }
    }
}
