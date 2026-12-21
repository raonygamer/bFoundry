#if defined(__aarch64__)
#include <foundry/fixes/aarch64/PhysicsVector.hpp>
#else
#include <foundry/fixes/amd64/PhysicsVector.hpp>
#endif

#include <foundry/fixes/ContactPreparation.hpp>

#include <foundry/fixes/ConstraintSolver.hpp>

#include <bit>
#include <cmath>

namespace foundry::fixes
{
    using namespace simd;

    /// World-space contact axes and their angular contributions to effective mass.
    namespace
    {
        using black::PhysicsBody;
        using black::Vector3;
        using black::Vector4;

        /// Packs a direction without reading the adjacent guest word.
        ///
        /// @param value Spatial components.
        /// @param w Fourth component for packed tensor columns.
        /// @return The four components in title order.
        inline Lanes Pack(const Vector3& value, float w = 0.f) noexcept
        {
            return Components(value[0], value[1], value[2], w);
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return The spatial cross product with an unused fourth lane.
        inline Lanes Cross(Lanes a, Lanes b) noexcept
        {
            const auto forward = Multiply(Shuffle<1, 2, 0, 3>(a, a), Shuffle<2, 0, 1, 3>(b, b));
            const auto reverse = Multiply(Shuffle<2, 0, 1, 3>(a, a), Shuffle<1, 2, 0, 3>(b, b));
            return Subtract(forward, reverse);
        }

        /// Three columns of a transform or three independent products before reduction.
        struct Columns
        {
            Lanes X; ///< First direction.
            Lanes Y; ///< Second direction.
            Lanes Z; ///< Third direction.

            /// @param value Input vector.
            /// @return The linear combination in the title's accumulation order.
            Lanes Apply(Lanes value) const noexcept
            {
                const auto x = Multiply(X, Shuffle<0, 0, 0, 0>(value, value));
                const auto y = Multiply(Y, Shuffle<1, 1, 1, 1>(value, value));
                const auto z = Multiply(Z, Shuffle<2, 2, 2, 2>(value, value));
                return Add(Add(x, y), z);
            }

            /// Changes from one vector per contact axis to one vector per world coordinate.
            void Transpose() noexcept
            {
                const auto xy = Shuffle<0, 1, 0, 1>(X, Y);
                const auto zw = Shuffle<2, 3, 2, 3>(X, Y);
                const auto low = Shuffle<0, 1, 0, 1>(Z, Broadcast(0.f));
                const auto high = Shuffle<2, 3, 2, 3>(Z, Broadcast(0.f));
                X = Shuffle<0, 2, 0, 2>(xy, low);
                Y = Shuffle<1, 3, 1, 3>(xy, low);
                Z = Shuffle<0, 2, 0, 2>(zw, high);
            }
        };

        /// Computes the three torques and the angular part of the effective inverse mass.
        ///
        /// @param body Participating body.
        /// @param offset Lever from body centre to contact point.
        /// @param axes Contact basis in world coordinates.
        /// @param response Receives the angular effect of a unit impulse on each axis.
        /// @return Component products of lever cross direction and the transformed torque.
        /// @note 0x7B1F0–0x7B38F unpack the symmetric tensor with YZ and ZZ in the last lanes.
        ///       Only the normal response replaces its last lane with inverse mass.
        inline Columns Respond(const PhysicsBody& body, Lanes offset, const Columns& axes, black::ContactResponse& response) noexcept
        {
            const auto [xx, xy, xz] = body.InverseInertiaX;
            const auto [zz, yy, yz] = body.InverseInertiaTail;
            const Columns inertia = {
                Components(xx, xy, xz, body.InverseMass),
                Components(xy, yy, yz, yz),
                Components(xz, yz, zz, zz),
            };
            const auto torque = [&](const Lanes axis, Vector4& result)
            {
                const auto lever = Cross(offset, axis);
                const auto rotation = inertia.Apply(lever);
                Store(result.data(), rotation);
                return Multiply(lever, rotation);
            };
            const auto normal = torque(axes.X, response.Normal);
            response.Normal[3] = body.InverseMass;
            return { normal, torque(axes.Y, response.Tangent), torque(axes.Z, response.Bitangent) };
        }

        /// Computes the normal, tangential and direct correction targets.
        ///
        /// @param projection Contact basis scaled by each effective mass.
        /// @param difference Relative displacement including impulses and, for the original solve, the gap.
        /// @param gap Signed distance vector between the original points.
        /// @param bounce Relative motion scaled by signed restitution.
        /// @param share Step in retail intervals, absent for the original arithmetic.
        /// @return Motion in XYZ and a separate overlap correction in W.
        /// @note At 0x7B866 SHUFPS selects the second lane of the Y product still in XMM1,
        ///       so only vertical motion contributes to restitution. Separation sums X and Z before Y.
        inline Vector4 Targets(const Columns& projection, Lanes difference, Lanes gap, Lanes bounce, std::optional<float> share) noexcept
        {
            auto motion = projection.Apply(difference);
            const auto x = MultiplyFirst(projection.X, gap);
            const auto y = MultiplyFirst(projection.Y, Shuffle<1, 1, 1, 1>(gap, gap));
            const auto z = MultiplyFirst(projection.Z, Shuffle<2, 2, 2, 2>(gap, gap));
            const auto separation = AddFirst(AddFirst(x, z), y);
            const auto rebound = MultiplyFirst(projection.Y, bounce);
            const auto zero = Broadcast(0.f);
            // A separated pair may still close the free distance. An existing overlap
            // belongs only to the position solve and never supplies friction or rebound.
            if (share)
                motion = AddFirst(motion, MinimumFirst(separation, zero));
            const auto approaching = AboveFirst(motion, rebound);
            const auto negative = AboveFirst(zero, separation);
            const auto separated = Mask(Exclude(negative, approaching), rebound);
            const auto both = Mask(negative, AboveFirst(zero, rebound));
            // Long frames can predict a contact far ahead. Let the pair close the gap
            // before applying restitution, otherwise the bounce cancels the free travel.
            const auto closing = share && *share > 1.f ? zero : Mask(Mask(both, approaching), AddFirst(separation, rebound));
            Vector4 result;
            Store(result.data(), SubtractFirst(motion, AddFirst(separated, closing)));
            result[3] = FirstLane(separation);
            if (share)
                result[3] *= PoseRecovery(*share);
            return result;
        }
    }

    black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b) noexcept
    {
        return PrepareContact(contact, a, b, std::nullopt);
    }

    black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b, std::optional<float> share) noexcept
    {
        return PrepareContact(contact, a, b, share, 0.f);
    }

    black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b, std::optional<float> share, float gravity) noexcept
    {
        const bool reverse = !(a.Flags & 4u);
        const bool pair = (a.Flags & b.Flags & 4u) != 0;
        const auto& first = reverse ? b : a;
        const auto& second = reverse ? a : b;
        const auto point = Pack(reverse ? contact.PointB : contact.PointA);
        const auto other = Pack(reverse ? contact.PointA : contact.PointB);
        const auto offset = Subtract(point, Pack(first.Position));
        const auto opposite = Subtract(other, Pack(second.Position));
        const auto gap = Subtract(other, point);
        const auto relative = Pack(contact.Relative);
        const auto origin = share ? Broadcast(0.f) : gap;
        const auto travel = reverse ? Subtract(origin, relative) : Add(origin, relative);
        float incident = contact.Relative[1];
        if (gravity != 0.f && !pair)
        {
            // Remove this step's gravity from the incident velocity. A rebound whose
            // upward speed cannot survive one gravity increment settles in this step.
            incident += reverse ? -gravity : gravity;
            if (std::abs(incident * contact.Restitution) <= std::abs(gravity))
                incident = 0.f;
        }
        const auto bounce = Broadcast(incident * (reverse ? contact.Restitution : -contact.Restitution));
        const auto sign = Broadcast(reverse ? -0.f : 0.f);
        Columns axes = {
            Toggle(Pack(contact.Normal), sign),
            Toggle(Pack(contact.Tangent), sign),
            Pack(contact.Bitangent),
        };

        black::ContactConstraint row;
        row.A = std::bit_cast<black::ConstraintAnchor>(offset);
        row.B = std::bit_cast<black::ConstraintAnchor>(opposite);
        row.A.BodyID = first.ID;
        row.B.BodyID = second.ID;
        Store(row.Axes[0].data(), axes.X);
        Store(row.Axes[1].data(), axes.Y);
        Store(row.Axes[2].data(), axes.Z);
        row.Axes[0][3] = std::bit_cast<float>(contact.Tag);
        row.Axes[1][3] = std::bit_cast<float>(reverse ? contact.B : contact.A);
        row.Axes[2][3] = std::bit_cast<float>(reverse ? contact.A : contact.B);
        row.Impulse = {};

        auto products = Respond(first, offset, axes, row.First);
        float inverseMass = first.InverseMass;
        Lanes change;
        if (pair)
        {
            const auto one = Add(Cross(Pack(first.Motion), offset), Pack(first.Impulse));
            const auto two = Add(Cross(Pack(second.Motion), opposite), Pack(second.Impulse));
            change = Subtract(two, one);
            const auto extra = Respond(second, opposite, axes, row.Second);
            products.X = Add(products.X, extra.X);
            products.Y = Add(products.Y, extra.Y);
            products.Z = Add(products.Z, extra.Z);
            inverseMass += second.InverseMass;
        }
        else
        {
            change = Subtract(Cross(offset, Pack(first.Motion)), Pack(first.Impulse));
            row.Second = {};
        }

        products.Transpose();
        const auto angular = Add(products.X, products.Y);
        const auto axial = Add(products.Z, Broadcast(inverseMass));
        const auto mass = Reciprocal(Add(angular, axial));
        axes.Transpose();
        const Columns projection = { Multiply(axes.X, mass), Multiply(axes.Y, mass), Multiply(axes.Z, mass) };
        row.Projection.X = std::bit_cast<black::ConstraintDirection>(projection.X);
        row.Projection.X.Flags = ((a.Flags | b.Flags) & 8u) | static_cast<std::uint32_t>(pair);
        Store(row.Projection.Y.data(), projection.Y);
        Store(row.Projection.Z.data(), projection.Z);
        row.Projection.Y[3] = contact.StaticFriction;
        row.Projection.Z[3] = contact.SlidingFriction;
        row.Target = Targets(projection, Add(change, travel), gap, bounce, share);
        return row;
    }
}
