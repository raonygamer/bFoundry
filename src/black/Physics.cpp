#include <foundry/black/Physics.hpp>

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
}
