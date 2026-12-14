#include <foundry/fixes/ConstraintSolver.hpp>

#include <foundry/fixes/JointPreparation.hpp>

#include <cstring>
#include <emmintrin.h>
#include <limits>

namespace foundry::fixes
{
    /// Packed single-precision arithmetic shared by the three USA constraint loops.
    namespace
    {
        /// Reads four words without requiring an aligned host allocation.
        ///
        /// @param value Components in title order.
        /// @return The four components as one register.
        inline __m128 Load(const black::Vector4& value)
        {
            return _mm_loadu_ps(value.data());
        }

        /// Selects one component for all axes.
        ///
        /// @tparam Axis Component index.
        /// @param value Source vector.
        /// @return Replicated component.
        template <int Axis>
        inline __m128 Splat(__m128 value)
        {
            return _mm_shuffle_ps(value, value, _MM_SHUFFLE(Axis, Axis, Axis, Axis));
        }

        /// Replicates one impulse on XYZ while preserving the separate lane used in the title's stores.
        ///
        /// @tparam Axis Motion coefficient for XYZ.
        /// @tparam Spare Coefficient for W.
        /// @param value Impulses in solver order.
        /// @return The two coefficients in the game's packed layout.
        template <int Axis, int Spare>
        inline __m128 Packed(__m128 value)
        {
            return _mm_shuffle_ps(value, value, _MM_SHUFFLE(Spare, Axis, Axis, Axis));
        }

        /// Replaces the fourth word of a packed column with its first component.
        ///
        /// @tparam Column A packed vector or a direction followed by a flag word.
        /// @param column Column from a contact or joint basis.
        /// @return XYZ and a copy of X, as at 0x77035 and 0x773BB.
        template <typename Column>
        inline __m128 Direction(const Column& column)
        {
            static_assert(sizeof(Column) == sizeof(__m128));
            __m128 value;
            std::memcpy(&value, &column, sizeof(value));
            return _mm_shuffle_ps(value, value, _MM_SHUFFLE(0, 2, 1, 0));
        }

        /// Products of cyclic coordinates, kept separate to round each partial sum as the game does.
        struct Lever
        {
            __m128 YZX; ///< Anchor coordinates in forward cyclic order.
            __m128 ZXY; ///< Anchor coordinates in reverse cyclic order.

            /// Prepares the lever once for both motion and direct correction.
            ///
            /// @param anchor Body-relative constraint point.
            explicit Lever(const black::ConstraintAnchor& anchor)
            {
                __m128 point;
                std::memcpy(&point, &anchor, sizeof(point));
                YZX = _mm_shuffle_ps(point, point, _MM_SHUFFLE(0, 0, 2, 1));
                ZXY = _mm_shuffle_ps(point, point, _MM_SHUFFLE(0, 1, 0, 2));
            }

            /// @param spin Angular response of this body.
            /// @return Positive products of offset cross spin.
            __m128 Forward(__m128 spin) const
            {
                return _mm_mul_ps(YZX, _mm_shuffle_ps(spin, spin, _MM_SHUFFLE(0, 1, 0, 2)));
            }

            /// @param spin Angular response of this body.
            /// @return Negative-side products of offset cross spin, before subtraction.
            __m128 Reverse(__m128 spin) const
            {
                return _mm_mul_ps(ZXY, _mm_shuffle_ps(spin, spin, _MM_SHUFFLE(0, 0, 2, 1)));
            }

            /// @param translation Accumulated linear contribution.
            /// @param spin Accumulated rotation.
            /// @return Negated point displacement of the first body.
            __m128 First(__m128 translation, __m128 spin) const
            {
                return _mm_sub_ps(_mm_sub_ps(Forward(spin), translation), Reverse(spin));
            }

            /// @param first Negated displacement of the first point.
            /// @param translation Second body's linear contribution.
            /// @param spin Second body's rotation.
            /// @return Relative point displacement in contact order at 0x76FFC–0x77012.
            __m128 Contact(__m128 first, __m128 translation, __m128 spin) const
            {
                return _mm_sub_ps(_mm_add_ps(_mm_add_ps(first, Reverse(spin)), translation), Forward(spin));
            }
        };

        /// Maps XYZ through a three-column transform without fusing the rounded products.
        ///
        /// @tparam FirstW Impulse packed with the first coefficient, as at 0x770F7 and 0x77414.
        /// @tparam SecondW Impulse packed with the second coefficient.
        /// @param x First column.
        /// @param y Second column.
        /// @param z Third column.
        /// @param value Coefficients in XYZ.
        /// @return Weighted sum of columns.
        template <int FirstW = 0, int SecondW = 1>
        inline __m128 Transform(__m128 x, __m128 y, __m128 z, __m128 value)
        {
            const auto xy = _mm_add_ps(_mm_mul_ps(x, Packed<0, FirstW>(value)), _mm_mul_ps(y, Packed<1, SecondW>(value)));
            return _mm_add_ps(xy, _mm_mul_ps(z, Splat<2>(value)));
        }

        /// Packs the independent translation correction into the normal's fourth lane.
        ///
        /// @tparam Axis World coordinate.
        /// @param motion Point displacement including correction.
        /// @param correction Direct component alone.
        /// @return Three copies of the motion coordinate and one of the correction coordinate.
        template <int Axis>
        inline __m128 ContactCoordinate(__m128 motion, __m128 correction)
        {
            const auto pair = _mm_shuffle_ps(motion, correction, _MM_SHUFFLE(Axis, Axis, Axis, Axis));
            return _mm_shuffle_ps(pair, pair, _MM_SHUFFLE(2, 0, 0, 0));
        }

        /// Applies unilateral normal constraints and the static to sliding friction transition.
        ///
        /// @tparam Split Whether to keep pose correction out of motion and friction.
        /// @param row Prepared material and accumulated impulse.
        /// @param motion Relative point motion.
        /// @param correction Relative direct displacement.
        /// @return New normal, tangent and separation impulses.
        /// @note At 0x77020 the point displacement includes correction. The friction limits at 0x77094
        ///       use the previous normal impulse. At equality the lower bound slides and the upper bound sticks.
        template <bool Split>
        inline __m128 ContactImpulse(const black::ContactConstraint& row, __m128 motion, __m128 correction)
        {
            const auto& basis = row.Projection;
            const auto total = Split ? motion : _mm_add_ps(motion, correction);
            const auto x = _mm_mul_ps(Direction(basis.X), ContactCoordinate<0>(total, correction));
            const auto y = _mm_mul_ps(Direction(basis.Y), ContactCoordinate<1>(total, correction));
            const auto z = _mm_mul_ps(Direction(basis.Z), ContactCoordinate<2>(total, correction));
            const auto previous = Load(row.Impulse);
            const auto residual = _mm_add_ps(z, _mm_add_ps(x, y));
            const auto trial = _mm_add_ps(_mm_add_ps(residual, Load(row.Target)), previous);

            const auto normal = _mm_sub_ss(_mm_setzero_ps(), previous);
            const auto tangents = _mm_shuffle_ps(normal, normal, _MM_SHUFFLE(1, 0, 0, 1));
            const auto limit = _mm_mul_ps(tangents, _mm_set1_ps(basis.Y[3]));
            const auto sliding = _mm_mul_ps(tangents, _mm_set1_ps(basis.Z[3]));
            constexpr float Maximum = std::numeric_limits<float>::max();
            const auto signs = _mm_setr_ps(Maximum, -0.f, -0.f, Maximum);
            const auto above = _mm_cmplt_ps(limit, trial);
            const auto lower = _mm_add_ps(_mm_and_ps(above, trial), _mm_andnot_ps(above, sliding));
            const auto below = _mm_cmpnlt_ps(_mm_xor_ps(limit, signs), lower);
            return _mm_add_ps(_mm_and_ps(below, lower), _mm_andnot_ps(below, _mm_xor_ps(sliding, signs)));
        }

        /// Adds equal and opposite responses to participating bodies.
        ///
        /// @tparam First Whether this is body A.
        /// @param field Accumulator in the world response pool.
        /// @param change Impulse scaled for this body.
        template <bool First>
        inline void Accumulate(black::Vector4& field, __m128 change)
        {
            const auto value = Load(field);
            _mm_storeu_ps(field.data(), First ? _mm_add_ps(value, change) : _mm_sub_ps(value, change));
        }

        /// Applies the direct normal separately from the three motion impulses.
        ///
        /// @tparam First Whether to add or subtract this response.
        /// @param body Accumulator for the anchor.
        /// @param response Inverse mass and angular response columns.
        /// @param linear World-space linear impulse.
        /// @param direct World-space separation impulse.
        /// @param delta Change in the contact's four impulses.
        template <bool First>
        inline void ApplyContact(black::BodyResponse& body, const black::ContactResponse& response, __m128 linear, __m128 direct, __m128 delta)
        {
            const auto normal = Load(response.Normal);
            const auto inverseMass = Splat<3>(normal);
            Accumulate<First>(body.Linear, _mm_mul_ps(linear, inverseMass));
            Accumulate<First>(body.Position, _mm_mul_ps(direct, inverseMass));
            Accumulate<First>(body.Angular, Transform<1, 1>(normal, Load(response.Tangent), Load(response.Bitangent), delta));
            Accumulate<First>(body.Rotation, _mm_mul_ps(normal, Packed<3, 2>(delta)));
        }

        /// Resolves one contact against the current pass's responses.
        ///
        /// @tparam Split Whether to keep pose correction out of motion and friction.
        /// @param pool Body responses indexed by anchor ID.
        /// @param row Prepared contact updated in place.
        template <bool Split>
        inline void SolveContact(black::BodyResponse* pool, black::ContactConstraint& row)
        {
            auto& a = pool[row.A.BodyID];
            const Lever first(row.A);
            auto motion = first.First(Load(a.Linear), Load(a.Angular));
            auto correction = first.First(Load(a.Position), Load(a.Rotation));
            const bool dynamic = (row.Projection.X.Flags & 1u) != 0;
            if (dynamic)
            {
                const auto& b = pool[row.B.BodyID];
                const Lever second(row.B);
                motion = second.Contact(motion, Load(b.Linear), Load(b.Angular));
                correction = second.Contact(correction, Load(b.Position), Load(b.Rotation));
            }
            const auto impulse = ContactImpulse<Split>(row, motion, correction);
            const auto delta = _mm_sub_ps(impulse, Load(row.Impulse));
            _mm_storeu_ps(row.Impulse.data(), impulse);
            const auto normal = Direction(row.Axes[0]);
            const auto linear = Transform<1, 1>(normal, Direction(row.Axes[1]), Direction(row.Axes[2]), delta);
            const auto direct = _mm_mul_ps(normal, Packed<3, 2>(delta));
            ApplyContact<true>(a, row.First, linear, direct, delta);
            if (dynamic)
            {
                ApplyContact<false>(pool[row.B.BodyID], row.Second, linear, direct, delta);
            }
        }

        /// Gathers three bounds stored in the fourth lanes of adjacent columns.
        ///
        /// @param x First packed column.
        /// @param y Second packed column.
        /// @param z Third packed column.
        /// @return Fourth components in XYZ order with Z repeated in W.
        inline __m128 FourthComponents(__m128 x, __m128 y, __m128 z)
        {
            const auto xy = _mm_shuffle_ps(x, y, _MM_SHUFFLE(3, 3, 3, 3));
            return _mm_shuffle_ps(xy, z, _MM_SHUFFLE(3, 3, 2, 0));
        }

        /// Resolves the positive and negative sides of three joint limits and keeps the packed bound.
        ///
        /// @param previous Three accumulated impulses and a bound to preserve.
        /// @param change Projected relative motion.
        /// @param positive Bias for a positive response.
        /// @param negative Bias for a negative response.
        /// @return Change in the three impulses, as at 0x77361–0x773A9.
        inline __m128 LimitJoint(black::Vector4& previous, __m128 change, __m128 positive, __m128 negative)
        {
            const auto old = Load(previous);
            const auto trial = _mm_add_ps(change, old);
            const auto zero = _mm_setzero_ps();
            const auto upper = _mm_max_ps(_mm_add_ps(positive, trial), zero);
            const auto lower = _mm_min_ps(_mm_add_ps(trial, negative), zero);
            const auto sum = _mm_add_ps(lower, upper);
            const auto zw = _mm_shuffle_ps(sum, old, _MM_SHUFFLE(3, 3, 2, 2));
            const auto result = _mm_shuffle_ps(sum, zw, _MM_SHUFFLE(2, 0, 1, 0));
            _mm_storeu_ps(previous.data(), result);
            return _mm_sub_ps(result, old);
        }

        /// Applies the impulse to the matching pair of accumulators.
        ///
        /// @tparam First Whether to add or subtract this response.
        /// @tparam Pose Whether the change is a direct correction.
        /// @param body Body response at this joint.
        /// @param response Packed angular columns and inverse mass.
        /// @param linear Linear impulse in world axes.
        /// @param delta Change along the three translational constraints.
        /// @param spin Change along the three rotational constraints.
        template <bool First, bool Pose>
        inline void ApplyJoint(black::BodyResponse& body, const black::JointResponse& response, __m128 linear, __m128 delta, __m128 spin)
        {
            const auto x = Load(response.Linear[0]);
            const auto z = Load(response.Linear[2]);
            const auto pitch = Load(response.Angular[0]);
            const auto yaw = Load(response.Angular[1]);
            const auto roll = FourthComponents(Load(response.Linear[1]), z, pitch);
            auto rotation = Transform<2, 1>(x, Load(response.Linear[1]), z, delta);
            rotation = _mm_add_ps(rotation, _mm_mul_ps(Splat<0>(spin), pitch));
            rotation = _mm_add_ps(rotation, _mm_mul_ps(Packed<1, 2>(spin), yaw));
            rotation = _mm_add_ps(rotation, _mm_mul_ps(Splat<2>(spin), roll));
            Accumulate<First>(Pose ? body.Position : body.Linear, _mm_mul_ps(linear, Splat<3>(x)));
            Accumulate<First>(Pose ? body.Rotation : body.Angular, rotation);
        }

        /// Resolves the linear and angular limits of a joint against the latest body motion.
        ///
        /// @tparam Pose Whether to use the independent pose bounds and responses.
        /// @param pool World response pool.
        /// @param row Joint updated in place.
        /// @note 0x772BB adds the second body's translation before subtracting its completed cross product.
        /// @param correction Per-link pose bounds and accumulators, required for the pose pass.
        template <bool Pose>
        inline void SolveJoint(black::BodyResponse* pool, black::JointConstraint& row, JointCorrection* correction)
        {
            auto& a = pool[row.A.BodyID];
            auto motion = Lever(row.A).First(Load(Pose ? a.Position : a.Linear), Load(Pose ? a.Rotation : a.Angular));
            auto rotation = _mm_sub_ps(_mm_setzero_ps(), Load(Pose ? a.Rotation : a.Angular));
            const bool dynamic = (row.Axes.X.Flags & 1u) != 0;
            if (dynamic)
            {
                const auto& b = pool[row.B.BodyID];
                const Lever second(row.B);
                const auto spin = Load(Pose ? b.Rotation : b.Angular);
                const auto cross = _mm_sub_ps(second.Forward(spin), second.Reverse(spin));
                motion = _mm_sub_ps(_mm_add_ps(motion, Load(Pose ? b.Position : b.Linear)), cross);
                rotation = _mm_add_ps(rotation, spin);
            }
            const auto x = Load(row.Projection[0].Linear);
            const auto y = Load(row.Projection[1].Linear);
            const auto z = Load(row.Projection[2].Linear);
            const auto rx = Load(row.Projection[0].Angular);
            const auto ry = Load(row.Projection[1].Angular);
            const auto rz = Load(row.Projection[2].Angular);
            const auto bounds = Pose ? Load(correction->AngularLow) : Load(row.AngularBounds);
            const auto negative = Pose ? Load(correction->AngularHigh) : FourthComponents(Load(row.LinearImpulse), Load(row.AngularImpulse), bounds);
            const auto delta = LimitJoint(Pose ? correction->LinearImpulse : row.LinearImpulse, Transform(x, y, z, motion), Pose ? Load(correction->LinearLow) : FourthComponents(x, y, z), Pose ? Load(correction->LinearHigh) : FourthComponents(rx, ry, rz));
            const auto spin = LimitJoint(Pose ? correction->AngularImpulse : row.AngularImpulse, Transform(rx, ry, rz, rotation), bounds, negative);
            const auto linear = Transform<0, 2>(Direction(row.Axes.X), Direction(row.Axes.Y), Load(row.Axes.Z), delta);
            ApplyJoint<true, Pose>(a, row.First, linear, delta, spin);
            if (dynamic)
            {
                ApplyJoint<false, Pose>(pool[row.B.BodyID], row.Second, linear, delta, spin);
            }
        }
    }

    void SolveConstraints(black::BodyResponse* responses, std::span<black::ContactConstraint> contacts, std::span<black::JointConstraint> joints, std::uint32_t iterations) noexcept
    {
        std::uint32_t pass = 0;
        do
        {
            for (auto& contact : contacts)
            {
                SolveContact<false>(responses, contact);
            }
            for (auto& joint : joints)
            {
                SolveJoint<false>(responses, joint, nullptr);
            }
        }
        while (++pass < iterations);
    }

    void SolveSplitConstraints(black::BodyResponse* responses, std::span<black::ContactConstraint> contacts, std::span<black::JointConstraint> joints, std::span<JointCorrection> corrections, std::uint32_t iterations) noexcept
    {
        if (corrections.size() != joints.size())
            return;
        std::uint32_t pass = 0;
        do
        {
            for (auto& contact : contacts)
                SolveContact<true>(responses, contact);
            for (std::size_t i = 0; i < joints.size(); ++i)
            {
                SolveJoint<false>(responses, joints[i], nullptr);
                SolveJoint<true>(responses, joints[i], &corrections[i]);
            }
        }
        while (++pass < iterations);
    }
}
