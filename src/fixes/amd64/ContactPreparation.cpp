#include <foundry/fixes/ContactPreparation.hpp>

#include <foundry/fixes/ConstraintSolver.hpp>

#include <bit>
#include <emmintrin.h>

namespace foundry::fixes
{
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
        inline __m128 Pack(const Vector3& value, float w = 0.f) noexcept
        {
            return _mm_setr_ps(value[0], value[1], value[2], w);
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return The spatial cross product with an unused fourth lane.
        inline __m128 Cross(__m128 a, __m128 b) noexcept
        {
            constexpr int YZX = _MM_SHUFFLE(3, 0, 2, 1);
            constexpr int ZXY = _MM_SHUFFLE(3, 1, 0, 2);
            const auto forward = _mm_mul_ps(_mm_shuffle_ps(a, a, YZX), _mm_shuffle_ps(b, b, ZXY));
            const auto reverse = _mm_mul_ps(_mm_shuffle_ps(a, a, ZXY), _mm_shuffle_ps(b, b, YZX));
            return _mm_sub_ps(forward, reverse);
        }

        /// Three columns of a transform or three independent products before reduction.
        struct Columns
        {
            __m128 X; ///< First direction.
            __m128 Y; ///< Second direction.
            __m128 Z; ///< Third direction.

            /// @param value Input vector.
            /// @return The linear combination in the title's accumulation order.
            __m128 Apply(__m128 value) const noexcept
            {
                const auto x = _mm_mul_ps(X, _mm_shuffle_ps(value, value, 0));
                const auto y = _mm_mul_ps(Y, _mm_shuffle_ps(value, value, 0x55));
                const auto z = _mm_mul_ps(Z, _mm_shuffle_ps(value, value, 0xAA));
                return _mm_add_ps(_mm_add_ps(x, y), z);
            }

            /// Changes from one vector per contact axis to one vector per world coordinate.
            void Transpose() noexcept
            {
                auto spare = _mm_setzero_ps();
                _MM_TRANSPOSE4_PS(X, Y, Z, spare);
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
        inline Columns Respond(const PhysicsBody& body, __m128 offset, const Columns& axes, black::ContactResponse& response) noexcept
        {
            const auto [xx, xy, xz] = body.InverseInertiaX;
            const auto [zz, yy, yz] = body.InverseInertiaTail;
            const Columns inertia = {
                _mm_setr_ps(xx, xy, xz, body.InverseMass),
                _mm_setr_ps(xy, yy, yz, yz),
                _mm_setr_ps(xz, yz, zz, zz),
            };
            const auto torque = [&](const __m128 axis, Vector4& result)
            {
                const auto lever = Cross(offset, axis);
                const auto rotation = inertia.Apply(lever);
                _mm_storeu_ps(result.data(), rotation);
                return _mm_mul_ps(lever, rotation);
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
        inline Vector4 Targets(const Columns& projection, __m128 difference, __m128 gap, __m128 bounce, std::optional<float> share) noexcept
        {
            auto motion = projection.Apply(difference);
            const auto x = _mm_mul_ss(projection.X, gap);
            const auto y = _mm_mul_ss(projection.Y, _mm_shuffle_ps(gap, gap, 0x55));
            const auto z = _mm_mul_ss(projection.Z, _mm_shuffle_ps(gap, gap, 0xAA));
            const auto separation = _mm_add_ss(_mm_add_ss(x, z), y);
            const auto rebound = _mm_mul_ss(projection.Y, _mm_shuffle_ps(bounce, bounce, 0x55));
            const auto zero = _mm_setzero_ps();
            // A separated pair may still close the free distance. An existing overlap
            // belongs only to the position solve and never supplies friction or rebound.
            if (share)
                motion = _mm_add_ss(motion, _mm_min_ss(separation, zero));
            const auto approaching = _mm_cmpnle_ss(motion, rebound);
            const auto negative = _mm_cmpnle_ss(zero, separation);
            const auto separated = _mm_and_ps(_mm_andnot_ps(negative, approaching), rebound);
            const auto both = _mm_and_ps(negative, _mm_cmpnle_ss(zero, rebound));
            const auto closing = _mm_and_ps(_mm_and_ps(both, approaching), _mm_add_ss(separation, rebound));
            Vector4 result;
            _mm_storeu_ps(result.data(), _mm_sub_ss(motion, _mm_add_ss(separated, closing)));
            result[3] = _mm_cvtss_f32(separation);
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
        const bool reverse = !(a.Flags & 4u);
        const bool pair = (a.Flags & b.Flags & 4u) != 0;
        const auto& first = reverse ? b : a;
        const auto& second = reverse ? a : b;
        const auto point = Pack(reverse ? contact.PointB : contact.PointA);
        const auto other = Pack(reverse ? contact.PointA : contact.PointB);
        const auto offset = _mm_sub_ps(point, Pack(first.Position));
        const auto opposite = _mm_sub_ps(other, Pack(second.Position));
        const auto gap = _mm_sub_ps(other, point);
        const auto relative = Pack(contact.Relative);
        const auto origin = share ? _mm_setzero_ps() : gap;
        const auto travel = reverse ? _mm_sub_ps(origin, relative) : _mm_add_ps(origin, relative);
        const auto bounce = _mm_mul_ps(relative, _mm_set1_ps(reverse ? contact.Restitution : -contact.Restitution));
        const auto sign = _mm_set1_ps(reverse ? -0.f : 0.f);
        Columns axes = {
            _mm_xor_ps(Pack(contact.Normal), sign),
            _mm_xor_ps(Pack(contact.Tangent), sign),
            Pack(contact.Bitangent),
        };

        black::ContactConstraint row;
        row.A = std::bit_cast<black::ConstraintAnchor>(offset);
        row.B = std::bit_cast<black::ConstraintAnchor>(opposite);
        row.A.BodyID = first.ID;
        row.B.BodyID = second.ID;
        _mm_storeu_ps(row.Axes[0].data(), axes.X);
        _mm_storeu_ps(row.Axes[1].data(), axes.Y);
        _mm_storeu_ps(row.Axes[2].data(), axes.Z);
        row.Axes[0][3] = std::bit_cast<float>(contact.Tag);
        row.Axes[1][3] = std::bit_cast<float>(reverse ? contact.B : contact.A);
        row.Axes[2][3] = std::bit_cast<float>(reverse ? contact.A : contact.B);
        row.Impulse = {};

        auto products = Respond(first, offset, axes, row.First);
        float inverseMass = first.InverseMass;
        __m128 change;
        if (pair)
        {
            const auto one = _mm_add_ps(Cross(Pack(first.Motion), offset), Pack(first.Impulse));
            const auto two = _mm_add_ps(Cross(Pack(second.Motion), opposite), Pack(second.Impulse));
            change = _mm_sub_ps(two, one);
            const auto extra = Respond(second, opposite, axes, row.Second);
            products.X = _mm_add_ps(products.X, extra.X);
            products.Y = _mm_add_ps(products.Y, extra.Y);
            products.Z = _mm_add_ps(products.Z, extra.Z);
            inverseMass += second.InverseMass;
        }
        else
        {
            change = _mm_sub_ps(Cross(offset, Pack(first.Motion)), Pack(first.Impulse));
            row.Second = {};
        }

        products.Transpose();
        const auto angular = _mm_add_ps(products.X, products.Y);
        const auto axial = _mm_add_ps(products.Z, _mm_set1_ps(inverseMass));
        const auto mass = _mm_rcp_ps(_mm_add_ps(angular, axial));
        axes.Transpose();
        const Columns projection = { _mm_mul_ps(axes.X, mass), _mm_mul_ps(axes.Y, mass), _mm_mul_ps(axes.Z, mass) };
        row.Projection.X = std::bit_cast<black::ConstraintDirection>(projection.X);
        row.Projection.X.Flags = ((a.Flags | b.Flags) & 8u) | static_cast<std::uint32_t>(pair);
        _mm_storeu_ps(row.Projection.Y.data(), projection.Y);
        _mm_storeu_ps(row.Projection.Z.data(), projection.Z);
        row.Projection.Y[3] = contact.StaticFriction;
        row.Projection.Z[3] = contact.SlidingFriction;
        row.Target = Targets(projection, _mm_add_ps(change, travel), gap, bounce, share);
        return row;
    }
}
