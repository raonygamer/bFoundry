#include <foundry/fixes/JointPreparation.hpp>

#include <foundry/fixes/ConstraintSolver.hpp>

#include <bit>
#include <cmath>
#include <limits>

namespace foundry::fixes
{
    namespace
    {
        using black::PhysicsBody;
        using black::Vector3;
        using black::Vector4;
        /// Three world-space directions for the independent constraint coordinates.
        using Basis = JointCoordinates::Basis;

        /// @param a First factor.
        /// @param b Second factor.
        /// @return Three-component dot product in the order used by the title.
        float Dot(const Vector3& a, const Vector3& b) noexcept
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        /// @param a First factor.
        /// @param b Second factor.
        /// @return Right-handed cross product.
        Vector3 Cross(const Vector3& a, const Vector3& b) noexcept
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }

        /// @param body World orientation.
        /// @param local Joint orientation relative to the body.
        /// @return Quaternion product at 0x77FB0.
        Vector4 Compose(const Vector4& body, const Vector4& local) noexcept
        {
            const auto [x, y, z, w] = body;
            const auto [i, j, k, r] = local;
            return { i * w + x * r + (y * k - z * j), j * w + y * r + (z * i - x * k), k * w + z * r + (x * j - y * i), w * r - (x * i + y * j + z * k) };
        }

        /// @param quaternion Joint orientation.
        /// @return Columns of the rotation at 0x78170, without a normalization step.
        Basis Axes(const Vector4& quaternion) noexcept
        {
            const auto [x, y, z, w] = quaternion;
            return {
                Vector3{ 1.f - (z * z * 2.f + y * y * 2.f), z * w * 2.f + y * x * 2.f, z * x * 2.f - y * w * 2.f },
                Vector3{ y * x * 2.f - z * w * 2.f, 1.f - (z * z * 2.f + x * x * 2.f), z * y * 2.f + w * x * 2.f },
                Vector3{ y * w * 2.f + z * x * 2.f, z * y * 2.f - w * x * 2.f, 1.f - (y * y * 2.f + x * x * 2.f) },
            };
        }

        /// Parts of the joint orientation matrix consumed by the angular limits.
        struct RelativeFrame
        {
            Basis Derivatives;   ///< First three columns of each locked coordinate.
            Vector4 Orientation; ///< Fourth column, assembled at 0x78848.
        };

        /// @param first Orientation of A's joint frame.
        /// @param second Orientation of B's joint frame.
        /// @return Rotation derivatives and signed errors between the two frames.
        /// @note The products at 0x78370 accumulate in a different order for each component.
        RelativeFrame CompareFrames(const Vector4& first, const Vector4& second) noexcept
        {
            const auto [ax, ay, az, aw] = first;
            const auto [bx, by, bz, bw] = second;
            RelativeFrame frame;
            frame.Derivatives[0] = { bx * ax + bw * aw - by * ay - bz * az, bw * az + bz * aw + by * ax + bx * ay, bx * az + bz * ax - by * aw - bw * ay };
            frame.Derivatives[1] = { by * ax + bx * ay - bz * aw - bw * az, by * ay + bw * aw - bz * az - bx * ax, bz * ay + by * az + bw * ax + bx * aw };
            frame.Derivatives[2] = { bw * ay + by * aw + bx * az + bz * ax, bz * ay + by * az - bx * aw - bw * ax, bz * az + bw * aw - bx * ax - by * ay };
            frame.Orientation = {
                bx * aw - bw * ax + by * az - bz * ay,
                by * aw - bw * ay + bz * ax - bx * az,
                bz * aw - bw * az + bx * ay - by * ax,
                bz * az + by * ay + bx * ax + bw * aw,
            };
            return frame;
        }

        /// @param body Body carrying the anchor.
        /// @param offset Local anchor displacement.
        /// @return World lever relative to the body's centre.
        Vector3 Lever(const PhysicsBody& body, const Vector4& offset) noexcept
        {
            Vector3 lever;
            for (std::size_t i = 0; i < 3; ++i)
            {
                lever[i] = offset[0] * body.AxisX[i] + offset[1] * body.AxisY[i] + offset[2] * body.AxisZ[i];
            }
            return lever;
        }

        /// @param body Body carrying the anchor.
        /// @param lever World lever relative to the body's centre.
        /// @return Predicted displacement including this step's external impulses.
        Vector3 Displacement(const PhysicsBody& body, const Vector3& lever) noexcept
        {
            const auto spin = Cross(body.Angular, lever);
            const auto rotation = Cross(body.Motion, lever);
            Vector3 displacement;
            for (std::size_t i = 0; i < 3; ++i)
            {
                displacement[i] = (spin[i] + body.Linear[i]) + (rotation[i] + body.Impulse[i]);
            }
            return displacement;
        }

        /// @param a First operand.
        /// @param b Second operand, selected on equal and unordered inputs by MINPS.
        /// @return Smaller operand.
        float Minimum(float a, float b) noexcept
        {
            return a < b ? a : b;
        }

        /// @param a First operand.
        /// @param b Second operand, selected on equal and unordered inputs by MAXPS.
        /// @return Larger operand.
        float Maximum(float a, float b) noexcept
        {
            return a > b ? a : b;
        }

        /// @param axis Derivative to turn into a unit world direction.
        /// @param fallback Joint-frame direction when the derivative vanishes.
        /// @return Derivative magnitude, or zero when the direction is indeterminate.
        float UnitDirection(Vector3& axis, const Vector3& fallback) noexcept
        {
            const float length = std::sqrt(Dot(axis, axis));
            if (length <= std::numeric_limits<float>::epsilon())
            {
                axis = fallback;
                return 0.f;
            }
            const float inverse = 1.f / length;
            for (auto& coordinate : axis)
                coordinate *= inverse;
            return length;
        }

        /// @param current Current projection of the constrained frame.
        /// @param slope Signed rate of change about the joint axis.
        /// @param target Smallest admissible projection.
        /// @return Signed angle to the boundary, or to the nearest reachable extremum.
        /// @note Along the axis the projection is current cos(angle) + slope sin(angle).
        ///       Dividing by the slope is ill-conditioned near either extremum.
        float RotationToLimit(float current, float slope, float target) noexcept
        {
            const float radius = std::sqrt(current * current + slope * slope);
            if (radius <= std::numeric_limits<float>::epsilon())
                return 0.f;
            const float start = std::atan2(std::abs(slope), current);
            const float end = std::acos(Maximum(-1.f, Minimum(1.f, target / radius)));
            const float angle = Maximum(0.f, start - end);
            return slope < 0.f ? -angle : angle;
        }

        /// Locks all three components to the shortest relative rotation. At half a turn
        /// the three component derivatives alone have no response along the rotation axis.
        ///
        /// @param joint Receives unit axes and signed angular errors.
        /// @param axes First joint frame in world space.
        /// @param relative Second joint frame relative to the first.
        void LockOrientation(JointCoordinates& joint, const Basis& axes, const Vector4& relative) noexcept
        {
            const auto [x, y, z, w] = relative;
            const float sine = std::sqrt(x * x + y * y + z * z);
            const float angle = 2.f * std::atan2(sine, std::abs(w));
            float scale = sine > 0.f ? angle / sine : 0.f;
            // At pi either path is equally short. Choose a consistent quaternion hemisphere.
            for (const float component : { w, x, y, z })
            {
                if (component != 0.f)
                {
                    if (component < 0.f)
                        scale = -scale;
                    break;
                }
            }
            joint.Angular = axes;
            joint.AngularLow = joint.AngularHigh = { x * scale, y * scale, z * scale };
        }

        /// Determines the angular axes and limits in the order of the two independent dispatches.
        ///
        /// @param joint Coordinates in original link order.
        /// @param first World orientation at the first anchor.
        /// @param second World orientation at the second anchor.
        /// @param limits Angular modes and thresholds.
        /// @param finiteRotation Resolve existing violations in radians on unit axes.
        /// @note 0x78E77 chooses swing. Each path joins the twist test at 0x79045.
        void BoundRotation(JointCoordinates& joint, const Vector4& first, const Vector4& second, const black::JointLimits& limits, bool finiteRotation) noexcept
        {
            const auto frame = CompareFrames(first, second);
            const Basis a = Axes(first);
            if (finiteRotation && limits.Swing == 0 && limits.Twist == 0)
                return LockOrientation(joint, a, frame.Orientation);
            const Basis relative = Axes(frame.Orientation);
            const Basis b = Axes(second);
            auto& axes = joint.Angular;
            auto& low = joint.AngularLow;
            auto& high = joint.AngularHigh;
            low.fill(-std::numeric_limits<float>::max());
            high.fill(std::numeric_limits<float>::max());
            const auto lock = [&](std::size_t i)
            {
                const auto& derivative = frame.Derivatives[i];
                if (finiteRotation)
                {
                    axes[i] = derivative;
                    const float length = UnitDirection(axes[i], a[i]);
                    // Quaternion components measure half angles. At exactly half a turn
                    // choose the same direction for either sign of the quaternion.
                    const float error = length == 0.f ? std::abs(frame.Orientation[i]) : frame.Orientation[i];
                    low[i] = high[i] = 2.f * std::atan2(error, length);
                    return;
                }
                axes[i] = { derivative[0] * 0.5f, derivative[1] * 0.5f, derivative[2] * 0.5f };
                low[i] = high[i] = frame.Orientation[i];
            };

            const float cosine = relative[0][0];
            axes[1] = b[1];
            axes[2] = b[2];
            switch (limits.Swing)
            {
            case 0:
                lock(1);
                lock(2);
                break;
            case 1:
                if (cosine < 0.999f)
                {
                    axes[1] = Cross(a[0], b[0]);
                    if (finiteRotation)
                    {
                        const float slope = UnitDirection(axes[1], a[1]);
                        if (limits.SwingCosine > cosine)
                            low[1] = RotationToLimit(cosine, slope, limits.SwingCosine);
                        else if (slope != 0.f)
                            low[1] = (limits.SwingCosine - cosine) / slope;
                    }
                    else
                    {
                        const float inverse = 1.f / std::sqrt(relative[2][0] * relative[2][0] + relative[1][0] * relative[1][0]);
                        for (float& component : axes[1])
                            component *= inverse;
                        low[1] = (limits.SwingCosine - cosine) * inverse;
                    }
                    axes[2] = Cross(axes[1], a[0]);
                    if (low[1] > 0.f)
                    {
                        low[2] = high[2] = 0.f;
                    }
                    else if (limits.SwingCosine > 0.f)
                    {
                        float range = cosine * cosine - limits.SwingCosine * limits.SwingCosine;
                        if (range > 0.f)
                        {
                            range = std::sqrt(range) / limits.SwingCosine;
                        }
                        low[2] = 0.f - range;
                        high[2] = range;
                    }
                }
                break;
            case 2:
            case 3:
                if (limits.Twist == 0)
                {
                    lock(2);
                }
                else
                {
                    axes[2] = Cross(a[0], b[1]);
                    const float error = 0.f - relative[1][0];
                    low[2] = high[2] = finiteRotation ? std::atan2(error, UnitDirection(axes[2], b[2])) : error;
                }
                if (limits.Swing == 2)
                {
                    const float slope = relative[2][0];
                    auto& bound = (slope < 0.f ? high : low)[1];
                    if (finiteRotation && limits.SwingCosine > cosine)
                        bound = RotationToLimit(cosine, slope, limits.SwingCosine);
                    else if (slope != 0.f)
                        bound = (limits.SwingCosine - cosine) / slope;
                }
                break;
            default:
                break;
            }
            switch (limits.Twist)
            {
            case 0:
                lock(0);
                break;
            case 1: {
                axes[0] = a[0];
                const float slope = relative[1][2] - relative[2][1];
                const float projection = relative[2][2] + relative[1][1];
                const float target = (cosine + 1.f) * limits.TwistCosine;
                auto& bound = (slope < 0.f ? high : low)[0];
                if (finiteRotation && target > projection)
                    bound = RotationToLimit(projection, slope, target);
                else if (slope != 0.f)
                    bound = (target - projection) / slope;
                break;
            }
            default:
                axes[0] = b[0];
                break;
            }
        }
    }

    JointCoordinates JointCoordinates::Compute(const black::PhysicsBody& a, const black::PhysicsBody& b, const black::JointFrames& frames, const black::JointLimits& limits, std::optional<float> share) noexcept
    {
        return Compute(a, b, frames, limits, share, nullptr);
    }

    JointCoordinates JointCoordinates::Compute(const black::PhysicsBody& a, const black::PhysicsBody& b, const black::JointFrames& frames, const black::JointLimits& limits, std::optional<float> share, JointCorrection* correction, bool finiteRotation) noexcept
    {
        JointCoordinates result;
        result.OffsetA = Lever(a, frames.OffsetA);
        result.OffsetB = Lever(b, frames.OffsetB);
        result.Linear = Axes(Compose(b.Orientation, frames.Linear));
        const Vector3 first = Displacement(a, result.OffsetA);
        const Vector3 second = Displacement(b, result.OffsetB);
        Vector3 motion;
        Vector3 gap;
        Vector3 spin;
        for (std::size_t i = 0; i < 3; ++i)
        {
            motion[i] = second[i] - first[i];
            if (correction)
            {
                gap[i] = (b.Position[i] + result.OffsetB[i]) - (a.Position[i] + result.OffsetA[i]);
            }
            else
            {
                gap[i] = (b.Position[i] + result.OffsetB[i] + second[i]) - (a.Position[i] + result.OffsetA[i] + first[i]);
                // At the retail duration the predicted gap is already final. Even subtracting and
                // adding the same motion can change its low bits before the iterative solve.
                if (share && *share != 1.f)
                {
                    gap[i] = motion[i] + (gap[i] - motion[i]) * *share;
                }
            }
            spin[i] = b.Angular[i] - a.Angular[i] + b.Motion[i] - a.Motion[i];
        }

        if (correction)
            *correction = {};
        BoundRotation(result, Compose(a.Orientation, frames.OrientationA), Compose(b.Orientation, frames.OrientationB), limits, correction && finiteRotation);
        for (std::size_t i = 0; i < 3; ++i)
        {
            const float error = Dot(result.Linear[i], gap);
            const float speed = Dot(result.Linear[i], motion);
            const float lower = error - limits.Motion[i];
            const float upper = error + limits.Motion[i];
            float& low = result.AngularLow[i];
            float& high = result.AngularHigh[i];
            float cap = i == 0 ? limits.TwistStep : limits.SwingStep;
            const float rotation = Dot(result.Angular[i], spin);
            if (correction)
            {
                // A locked axis blocks relative velocity. A limit only blocks motion further
                // out of range. Recover existing error directly, without a launch on release.
                const float interval = share.value_or(1.f);
                const float recovery = PoseRecovery(interval);
                const float slack = limits.Separation[i];
                correction->LinearLow[i] = Maximum(lower, Minimum(-slack, upper)) * recovery;
                correction->LinearHigh[i] = Minimum(upper, Maximum(slack, lower)) * recovery;
                result.LinearLow[i] = speed + Maximum(Minimum(lower, 0.f), -slack);
                result.LinearHigh[i] = speed + Minimum(Maximum(upper, 0.f), slack);

                // Apply the per-axis limit in joint coordinates before inverse inertia.
                correction->AngularLow[i] = Maximum(-cap, Minimum(low, cap)) * recovery;
                correction->AngularHigh[i] = Maximum(-cap, Minimum(high, cap)) * recovery;
                cap *= interval;
                const bool locked = low == high;
                low = locked ? rotation : rotation + Maximum(-cap, Minimum(low, 0.f));
                high = locked ? rotation : rotation + Minimum(cap, Maximum(high, 0.f));
                continue;
            }
            result.LinearLow[i] = Maximum(lower, Minimum(speed - limits.Separation[i], upper));
            result.LinearHigh[i] = Minimum(upper, Maximum(speed + limits.Separation[i], lower));

            if (share)
            {
                const bool locked = low == high;
                if (locked || low > 0.f)
                {
                    low *= *share;
                }
                if (locked || high < 0.f)
                {
                    high *= *share;
                }
                cap *= *share;
            }
            const float minimum = low + rotation;
            const float maximum = high + rotation;
            low = Maximum(minimum, Minimum(rotation - cap, maximum));
            high = Minimum(maximum, Maximum(rotation + cap, minimum));
        }
        return result;
    }

    namespace
    {
        /// @param body Source of the symmetric inverse inertia tensor.
        /// @param torque World-space torque applied about the centre.
        /// @return Angular displacement per unit impulse.
        Vector3 Response(const PhysicsBody& body, const Vector3& torque) noexcept
        {
            const auto [xx, xy, xz] = body.InverseInertiaX;
            const auto [zz, yy, yz] = body.InverseInertiaTail;
            const auto [x, y, z] = torque;
            return { xx * x + xy * y + xz * z, xy * x + yy * y + yz * z, xz * x + yz * y + zz * z };
        }

        /// Denominators of the six effective masses.
        struct Resistance
        {
            Vector3 Linear;  ///< Mass and lever contribution.
            Vector3 Angular; ///< Pure rotation contribution.
        };

        /// @param output Five packed response columns for this body.
        /// @param body Participating body.
        /// @param lever World anchor relative to this body.
        /// @param joint Unscaled coordinates in the joint frame.
        /// @return Contribution of this body to the six denominators.
        /// @note At 0x7A887 the final rotation column occupies the W lanes of three other columns.
        Resistance PrepareResponse(black::JointResponse& output, const PhysicsBody& body, const Vector3& lever, const JointCoordinates& joint) noexcept
        {
            Resistance result;
            Basis angular;
            for (std::size_t i = 0; i < 3; ++i)
            {
                const Vector3 torque = Cross(lever, joint.Linear[i]);
                const Vector3 translation = Response(body, torque);
                angular[i] = Response(body, joint.Angular[i]);
                result.Linear[i] = Dot(translation, torque) + body.InverseMass;
                result.Angular[i] = Dot(angular[i], joint.Angular[i]);
                output.Linear[i] = { translation[0], translation[1], translation[2], 0.f };
            }
            output.Linear[0][3] = body.InverseMass;
            output.Linear[1][3] = angular[2][0];
            output.Linear[2][3] = angular[2][1];
            output.Angular[0] = { angular[0][0], angular[0][1], angular[0][2], angular[2][2] };
            output.Angular[1] = { angular[1][0], angular[1][1], angular[1][2], 0.f };
            return result;
        }
    }

    void JointCoordinates::Write(black::JointConstraint& row, const black::PhysicsBody& a, const black::PhysicsBody& b, black::GPointer<black::PhysicsJoint> source, std::uint32_t flags) const noexcept
    {
        Write(row, a, b, source, flags, nullptr);
    }

    void JointCoordinates::Write(black::JointConstraint& row, const black::PhysicsBody& a, const black::PhysicsBody& b, black::GPointer<black::PhysicsJoint> source, std::uint32_t flags, JointCorrection* correction) const noexcept
    {
        const bool reverse = (a.Flags & 4) == 0;
        const bool pair = (a.Flags & b.Flags & 4) != 0;
        const PhysicsBody& first = reverse ? b : a;
        const PhysicsBody& second = reverse ? a : b;
        row.A = { reverse ? OffsetB : OffsetA, first.ID };
        row.B = { reverse ? OffsetA : OffsetB, second.ID };
        row.Axes.X = { Linear[0], (flags << 1) | static_cast<std::uint32_t>(pair) };
        row.Axes.Y = { Linear[1][0], Linear[1][1], Linear[1][2], std::bit_cast<float>(source.GetAddress()) };
        row.Axes.Z = { Linear[2][0], Linear[2][1], Linear[2][2], 0.f };
        Resistance total = PrepareResponse(row.First, first, row.A.Offset, *this);
        if (pair)
        {
            const auto other = PrepareResponse(row.Second, second, row.B.Offset, *this);
            for (std::size_t i = 0; i < 3; ++i)
            {
                total.Linear[i] += other.Linear[i];
                total.Angular[i] += other.Angular[i];
            }
        }
        else
        {
            row.Second.Linear[0][3] = second.InverseMass;
            row.Second.Angular[1][3] = 0.f;
        }
        row.LinearImpulse = {};
        row.AngularImpulse = {};
        Vector3 high;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const float linear = 1.f / total.Linear[i];
            const float angular = 0.5f / total.Angular[i];
            for (std::size_t component = 0; component < 3; ++component)
            {
                row.Projection[component].Linear[i] = Linear[i][component] * linear;
                row.Projection[component].Angular[i] = Angular[i][component] * angular;
            }
            row.Projection[i].Linear[3] = (reverse ? -LinearHigh[i] : LinearLow[i]) * linear;
            row.Projection[i].Angular[3] = (reverse ? -LinearLow[i] : LinearHigh[i]) * linear;
            row.AngularBounds[i] = (reverse ? -AngularHigh[i] : AngularLow[i]) * angular;
            high[i] = (reverse ? -AngularLow[i] : AngularHigh[i]) * angular;
            if (correction)
            {
                const auto scale = [reverse, i](Vector4& lowBound, Vector4& highBound, float mass)
                {
                    const float lower = lowBound[i];
                    lowBound[i] = (reverse ? -highBound[i] : lower) * mass;
                    highBound[i] = (reverse ? -lower : highBound[i]) * mass;
                };
                scale(correction->LinearLow, correction->LinearHigh, linear);
                scale(correction->AngularLow, correction->AngularHigh, angular);
            }
        }
        row.LinearImpulse[3] = high[0];
        row.AngularImpulse[3] = high[1];
        row.AngularBounds[3] = high[2];
    }
}
