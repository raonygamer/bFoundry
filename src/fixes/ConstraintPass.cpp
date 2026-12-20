#if defined(__aarch64__)
#include <foundry/fixes/aarch64/PhysicsVector.hpp>
#else
#include <foundry/fixes/amd64/PhysicsVector.hpp>
#endif

#include <foundry/fixes/ConstraintSolver.hpp>

#include <foundry/fixes/JointPreparation.hpp>

#include <cstring>
#include <limits>

namespace foundry::fixes
{
    using namespace simd;

    /// Packed single-precision arithmetic shared by the three USA constraint loops.
    namespace
    {
        /// Reads four words without requiring an aligned host allocation.
        ///
        /// @param value Components in title order.
        /// @return The four components as one register.
        inline Lanes Load(const black::Vector4& value)
        {
            return Read(value.data());
        }

        /// Selects one component for all axes.
        ///
        /// @tparam Axis Component index.
        /// @param value Source vector.
        /// @return Replicated component.
        template <int Axis>
        inline Lanes Splat(Lanes value)
        {
            return Shuffle<Axis, Axis, Axis, Axis>(value, value);
        }

        /// Replicates one impulse on XYZ while preserving the separate lane used in the title's stores.
        ///
        /// @tparam Axis Motion coefficient for XYZ.
        /// @tparam Spare Coefficient for W.
        /// @param value Impulses in solver order.
        /// @return The two coefficients in the game's packed layout.
        template <int Axis, int Spare>
        inline Lanes Packed(Lanes value)
        {
            return Shuffle<Axis, Axis, Axis, Spare>(value, value);
        }

        /// Replaces the fourth word of a packed column with its first component.
        ///
        /// @tparam Column A packed vector or a direction followed by a flag word.
        /// @param column Column from a contact or joint basis.
        /// @return XYZ and a copy of X, as at 0x77035 and 0x773BB.
        template <typename Column>
        inline Lanes Direction(const Column& column)
        {
            static_assert(sizeof(Column) == sizeof(Lanes));
            Lanes value;
            std::memcpy(&value, &column, sizeof(value));
            return Shuffle<0, 1, 2, 0>(value, value);
        }

        /// Products of cyclic coordinates, kept separate to round each partial sum as the game does.
        struct Lever
        {
            Lanes YZX; ///< Anchor coordinates in forward cyclic order.
            Lanes ZXY; ///< Anchor coordinates in reverse cyclic order.

            /// Prepares the lever once for both motion and direct correction.
            ///
            /// @param anchor Body-relative constraint point.
            explicit Lever(const black::ConstraintAnchor& anchor)
            {
                Lanes point;
                std::memcpy(&point, &anchor, sizeof(point));
                YZX = Shuffle<1, 2, 0, 0>(point, point);
                ZXY = Shuffle<2, 0, 1, 0>(point, point);
            }

            /// @param spin Angular response of this body.
            /// @return Positive products of offset cross spin.
            Lanes Forward(Lanes spin) const
            {
                return Multiply(YZX, Shuffle<2, 0, 1, 0>(spin, spin));
            }

            /// @param spin Angular response of this body.
            /// @return Negative-side products of offset cross spin, before subtraction.
            Lanes Reverse(Lanes spin) const
            {
                return Multiply(ZXY, Shuffle<1, 2, 0, 0>(spin, spin));
            }

            /// @param translation Accumulated linear contribution.
            /// @param spin Accumulated rotation.
            /// @return Negated point displacement of the first body.
            Lanes First(Lanes translation, Lanes spin) const
            {
                return Subtract(Subtract(Forward(spin), translation), Reverse(spin));
            }

            /// @param first Negated displacement of the first point.
            /// @param translation Second body's linear contribution.
            /// @param spin Second body's rotation.
            /// @return Relative point displacement in contact order at 0x76FFC–0x77012.
            Lanes Contact(Lanes first, Lanes translation, Lanes spin) const
            {
                return Subtract(Add(Add(first, Reverse(spin)), translation), Forward(spin));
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
        inline Lanes Transform(Lanes x, Lanes y, Lanes z, Lanes value)
        {
            const auto xy = Add(Multiply(x, Packed<0, FirstW>(value)), Multiply(y, Packed<1, SecondW>(value)));
            return Add(xy, Multiply(z, Splat<2>(value)));
        }

        /// Packs the independent translation correction into the normal's fourth lane.
        ///
        /// @tparam Axis World coordinate.
        /// @param motion Point displacement including correction.
        /// @param correction Direct component alone.
        /// @return Three copies of the motion coordinate and one of the correction coordinate.
        template <int Axis>
        inline Lanes ContactCoordinate(Lanes motion, Lanes correction)
        {
            const auto pair = Shuffle<Axis, Axis, Axis, Axis>(motion, correction);
            return Shuffle<0, 0, 0, 2>(pair, pair);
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
        inline Lanes ContactImpulse(const black::ContactConstraint& row, Lanes motion, Lanes correction)
        {
            const auto& basis = row.Projection;
            const auto total = Split ? motion : Add(motion, correction);
            const auto x = Multiply(Direction(basis.X), ContactCoordinate<0>(total, correction));
            const auto y = Multiply(Direction(basis.Y), ContactCoordinate<1>(total, correction));
            const auto z = Multiply(Direction(basis.Z), ContactCoordinate<2>(total, correction));
            const auto previous = Load(row.Impulse);
            const auto residual = Add(z, Add(x, y));
            const auto trial = Add(Add(residual, Load(row.Target)), previous);

            const auto normal = SubtractFirst(Broadcast(0.f), previous);
            const auto tangents = Shuffle<1, 0, 0, 1>(normal, normal);
            const auto limit = Multiply(tangents, Broadcast(basis.Y[3]));
            const auto sliding = Multiply(tangents, Broadcast(basis.Z[3]));
            constexpr float Maximum = std::numeric_limits<float>::max();
            const auto signs = Components(Maximum, -0.f, -0.f, Maximum);
            const auto above = Less(limit, trial);
            const auto lower = Add(Mask(above, trial), Exclude(above, sliding));
            const auto below = NotLess(Toggle(limit, signs), lower);
            return Add(Mask(below, lower), Exclude(below, Toggle(sliding, signs)));
        }

        /// Adds equal and opposite responses to participating bodies.
        ///
        /// @tparam First Whether this is body A.
        /// @param field Accumulator in the world response pool.
        /// @param change Impulse scaled for this body.
        template <bool First>
        inline void Accumulate(black::Vector4& field, Lanes change)
        {
            const auto value = Load(field);
            Store(field.data(), First ? Add(value, change) : Subtract(value, change));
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
        inline void ApplyContact(black::BodyResponse& body, const black::ContactResponse& response, Lanes linear, Lanes direct, Lanes delta)
        {
            const auto normal = Load(response.Normal);
            const auto inverseMass = Splat<3>(normal);
            Accumulate<First>(body.Linear, Multiply(linear, inverseMass));
            Accumulate<First>(body.Position, Multiply(direct, inverseMass));
            Accumulate<First>(body.Angular, Transform<1, 1>(normal, Load(response.Tangent), Load(response.Bitangent), delta));
            Accumulate<First>(body.Rotation, Multiply(normal, Packed<3, 2>(delta)));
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
            const auto delta = Subtract(impulse, Load(row.Impulse));
            Store(row.Impulse.data(), impulse);
            const auto normal = Direction(row.Axes[0]);
            const auto linear = Transform<1, 1>(normal, Direction(row.Axes[1]), Direction(row.Axes[2]), delta);
            const auto direct = Multiply(normal, Packed<3, 2>(delta));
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
        inline Lanes FourthComponents(Lanes x, Lanes y, Lanes z)
        {
            const auto xy = Shuffle<3, 3, 3, 3>(x, y);
            return Shuffle<0, 2, 3, 3>(xy, z);
        }

        /// Resolves the positive and negative sides of three joint limits and keeps the packed bound.
        ///
        /// @param previous Three accumulated impulses and a bound to preserve.
        /// @param change Projected relative motion.
        /// @param positive Bias for a positive response.
        /// @param negative Bias for a negative response.
        /// @return Change in the three impulses, as at 0x77361–0x773A9.
        inline Lanes LimitJoint(black::Vector4& previous, Lanes change, Lanes positive, Lanes negative)
        {
            const auto old = Load(previous);
            const auto trial = Add(change, old);
            const auto zero = Broadcast(0.f);
            const auto upper = Maximum(Add(positive, trial), zero);
            const auto lower = Minimum(Add(trial, negative), zero);
            const auto sum = Add(lower, upper);
            const auto zw = Shuffle<2, 2, 3, 3>(sum, old);
            const auto result = Shuffle<0, 1, 0, 2>(sum, zw);
            Store(previous.data(), result);
            return Subtract(result, old);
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
        inline void ApplyJoint(black::BodyResponse& body, const black::JointResponse& response, Lanes linear, Lanes delta, Lanes spin)
        {
            const auto x = Load(response.Linear[0]);
            const auto z = Load(response.Linear[2]);
            const auto pitch = Load(response.Angular[0]);
            const auto yaw = Load(response.Angular[1]);
            const auto roll = FourthComponents(Load(response.Linear[1]), z, pitch);
            auto rotation = Transform<2, 1>(x, Load(response.Linear[1]), z, delta);
            rotation = Add(rotation, Multiply(Splat<0>(spin), pitch));
            rotation = Add(rotation, Multiply(Packed<1, 2>(spin), yaw));
            rotation = Add(rotation, Multiply(Splat<2>(spin), roll));
            Accumulate<First>(Pose ? body.Position : body.Linear, Multiply(linear, Splat<3>(x)));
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
            auto rotation = Subtract(Broadcast(0.f), Load(Pose ? a.Rotation : a.Angular));
            const bool dynamic = (row.Axes.X.Flags & 1u) != 0;
            if (dynamic)
            {
                const auto& b = pool[row.B.BodyID];
                const Lever second(row.B);
                const auto spin = Load(Pose ? b.Rotation : b.Angular);
                const auto cross = Subtract(second.Forward(spin), second.Reverse(spin));
                motion = Subtract(Add(motion, Load(Pose ? b.Position : b.Linear)), cross);
                rotation = Add(rotation, spin);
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
