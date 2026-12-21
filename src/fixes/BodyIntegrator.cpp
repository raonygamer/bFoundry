#include <foundry/fixes/BodyIntegrator.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace foundry::fixes
{
    namespace
    {
        using black::PhysicsBody;
        using black::Vector3;

        /// Advances the quaternion and generates the basis from the same unnormalized products.
        ///
        /// @param body Body whose local frame rotates.
        /// @param spin World rotation including the one-step joint and contact correction.
        /// @note 0x775F0 applies the quaternion derivative. The basis at 0x776D0 uses the reciprocal
        ///       squared length directly. Recomputing it from the normalized quaternion changes rounding.
        void Rotate(PhysicsBody& body, const Vector3& spin) noexcept
        {
            const auto [x, y, z, w] = body.Orientation;
            const float qx = x + 0.5f * (spin[1] * z - spin[2] * y + spin[0] * w);
            const float qy = y + 0.5f * (spin[2] * x - spin[0] * z + spin[1] * w);
            const float qz = z + 0.5f * (spin[0] * y - spin[1] * x + spin[2] * w);
            const float qw = w - 0.5f * (spin[0] * x + spin[1] * y + spin[2] * z);
            const float inverse = 1.f / (qw * qw + qy * qy + qz * qz + qx * qx);
            const float lengthFactor = std::sqrt(inverse);
            body.Orientation = { qx * lengthFactor, qy * lengthFactor, qz * lengthFactor, qw * lengthFactor };

            const float scale = 2.f * inverse;
            const float xx = qx * qx * scale;
            const float yy = qy * qy * scale;
            const float zz = qz * qz * scale;
            const float xy = qx * qy * scale;
            const float yz = qy * qz * scale;
            const float zx = qz * qx * scale;
            const float wx = qw * qx * scale;
            const float wy = qw * qy * scale;
            const float wz = qw * qz * scale;
            body.AxisX = { 1.f - (yy + zz), wz + xy, zx - wy };
            body.AxisY = { xy - wz, 1.f - (zz + xx), yz + wx };
            body.AxisZ = { zx + wy, yz - wx, 1.f - (yy + xx) };
        }

        /// Rotates the diagonal inverse inertia tensor into the world frame.
        ///
        /// @param body Body with its new rotation basis.
        /// @param moments Reciprocal principal moments in local space.
        /// @note The packed products at 0x77A68 and the scalar sums ending at 0x77D82 accumulate
        ///       the six entries in different orders.
        void RotateInertia(PhysicsBody& body, const Vector3& moments) noexcept
        {
            const auto& x = body.AxisX;
            const auto& y = body.AxisY;
            const auto& z = body.AxisZ;
            Vector3 sx, sy, sz;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                sx[i] = x[i] * moments[0];
                sy[i] = y[i] * moments[1];
                sz[i] = z[i] * moments[2];
                body.InverseInertiaX[i] = sx[i] * x[0] + sy[i] * y[0] + sz[i] * z[0];
            }
            body.InverseInertiaTail = {
                z[2] * sz[2] + y[2] * sy[2] + x[2] * sx[2],
                sy[1] * y[1] + z[1] * sz[1] + sx[1] * x[1],
                sy[2] * y[1] + z[1] * sz[2] + sx[2] * x[1],
            };
        }

        /// Applies retention over the current step, then limits the motion carried forward.
        ///
        /// @param velocity Translation or spin per step.
        /// @param damping Fraction lost in one console step.
        /// @param limit Magnitude allowed in one console step.
        /// @param share Duration in console steps.
        /// @return Squared magnitude used for sleeping. At the cap the title uses the squared
        ///         limit itself, avoiding a second rounding of the normalized velocity.
        float DampAndLimit(Vector3& velocity, float damping, float limit, float share) noexcept
        {
            float gain = 1.f - damping;
            if (gain > 0.f && gain != 1.f && share != 1.f)
            {
                gain = std::pow(gain, share);
            }
            for (float& component : velocity)
            {
                component *= gain;
            }
            const auto [x, y, z] = velocity;
            const float squared = x * x + y * y + z * z;
            const float maximum = limit * share;
            const float cap = maximum * maximum;
            if (squared > cap)
            {
                const float scale = std::sqrt(cap / squared);
                for (float& component : velocity)
                {
                    component *= scale;
                }
                return cap;
            }
            return squared;
        }
    }

    void BodyIntegrator::Integrate(PhysicsBody& body, black::BodyResponse& response, const black::BodyProperties& properties) const noexcept
    {
        Vector3 spin;
        for (std::size_t i = 0; i < spin.size(); ++i)
        {
            body.Linear[i] = body.Linear[i] + body.Impulse[i] + response.Linear[i];
            body.Angular[i] = body.Angular[i] + body.Motion[i] + response.Angular[i];
            body.Position[i] = body.Position[i] + response.Position[i] + body.Linear[i];
            spin[i] = body.Angular[i] + response.Rotation[i];
        }
        // In free flight the last velocity includes all of this frame's gravity.
        // Sum the retail velocity staircase instead: n(n+1)/2 rather than n².
        // A constraint already chose the allowed displacement for the entire frame.
        if (Share > 1.f && response.Linear[0] == 0.f && response.Linear[1] == 0.f && response.Linear[2] == 0.f)
        {
            const float excess = 0.5f * (1.f - 1.f / Share);
            for (std::size_t i = 0; i < body.Position.size(); ++i)
                body.Position[i] -= World.GravityStep[i] * excess;
        }
        Rotate(body, spin);
        RotateInertia(body, properties.InverseInertia);
        body.InverseMass = properties.InverseMass;

        const float angular = DampAndLimit(body.Angular, properties.AngularDamping, properties.AngularLimit, Share);
        const float linear = DampAndLimit(body.Linear, properties.LinearDamping, properties.LinearLimit, Share);
        const float motion = properties.AngularWeight * body.InverseMass * angular + linear;
        if (motion < World.RestLimit)
        {
            body.RestCount = std::min(body.RestCount, World.RestSteps);
            if (RestTicks && body.ImpulseSquared >= motion)
            {
                body.RestCount += std::min<std::uint32_t>(RestTicks, World.RestSteps - body.RestCount);
            }
        }
        else
        {
            body.RestCount = 0;
        }
        // A two-step contact oscillation can rise on every fourth sample. Compare
        // consecutive checks, while still resetting immediately on any excursion.
        if (RestTicks || !SampleRest || motion >= World.RestLimit)
            body.ImpulseSquared = motion;
        response = {};
        std::copy_n(World.GravityStep.begin(), body.Impulse.size(), body.Impulse.begin());
        body.Motion = {};
    }
}
