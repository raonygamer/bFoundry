#include <foundry/game/Posture.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace foundry::game
{
    namespace
    {
        using black::MuzzleTransform;
        using black::Vector3;
        using black::WeaponBones;

        constexpr unsigned Pelvis = 2;                    ///< Common root of the thigh and spine chains.
        constexpr unsigned Thorax = 6;                    ///< Last spine joint before the two clavicles.
        constexpr unsigned Thigh = WeaponBones::Head + 1; ///< First of two hip, knee, ankle and foot chains.
        static_assert(Thigh + 8 == WeaponBones::SoldierJoints);

        /// @param value Joint axis or homogeneous position.
        /// @return Its spatial components.
        Vector3 XYZ(const black::Vector4& value) noexcept
        {
            return { value[0], value[1], value[2] };
        }

        /// @param from Initial position.
        /// @param to Final position.
        /// @return Directed offset between them.
        Vector3 Offset(Vector3 from, Vector3 to) noexcept
        {
            return { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
        }

        /// @param a Position.
        /// @param b Displacement.
        /// @return The displaced position.
        Vector3 Add(Vector3 a, Vector3 b) noexcept
        {
            return { a[0] + b[0], a[1] + b[1], a[2] + b[2] };
        }

        /// @param a Direction or offset.
        /// @return Its squared length.
        float Squared(Vector3 a) noexcept
        {
            return a[0] * a[0] + a[1] * a[1] + a[2] * a[2];
        }

        /// Rotate all three axes, preserving the palette's fourth words.
        /// @param frame Joint to place.
        /// @param rotation Rotation in model coordinates.
        /// @param position New joint centre.
        void Place(MuzzleTransform& frame, const Swing& rotation, Vector3 position) noexcept
        {
            for (auto* axis : { &frame.Right, &frame.Up, &frame.Forward })
                std::ranges::copy(rotation.Apply(XYZ(*axis)), axis->begin());
            std::ranges::copy(position, frame.Position.begin());
        }

        /// One leg of the original animation and its new hip location.
        struct Footing
        {
            Vector3 Hip;   ///< Animated hip.
            Vector3 Knee;  ///< Animated knee.
            Vector3 Ankle; ///< Foot plant or current point of the stride.
            Vector3 Root;  ///< Shifted hip.
            Limb Chain;    ///< Rotations for the new leg.

            /// @param drop Shared vertical offset, never raising either hip.
            /// @return Whether the leg has a valid reach in the horizontal plane.
            bool Lower(float& drop) const noexcept
            {
                const float length = std::sqrt(Squared(Offset(Hip, Knee))) + std::sqrt(Squared(Offset(Knee, Ankle))) - .006f;
                const auto leg = Offset(Ankle, Root);
                const float rise = length * length - leg[0] * leg[0] - leg[2] * leg[2];
                if (!(length > 0.f && rise > 0.f))
                    return false;
                drop = std::min(drop, std::sqrt(rise) - leg[1]);
                return drop >= -.18f;
            }

            /// @param drop Pelvis height correction shared by both legs.
            /// @return Whether the original leg can still meet its own ankle.
            bool Plant(float drop) noexcept
            {
                Root[1] += drop;
                const auto shift = Offset(Hip, Root);
                // Preserve the animated bend plane. A fully straight knee needs
                // an explicit pole to keep it from folding backwards on transfer.
                const auto chord = Offset(Hip, Ankle);
                auto pole = Offset(Hip, Knee);
                const float span = Squared(chord);
                if (!(span > .0001f))
                    return false;
                const float projection = (pole[0] * chord[0] + pole[1] * chord[1] + pole[2] * chord[2]) / span;
                for (unsigned axis = 0; axis != 3; ++axis)
                    pole[axis] -= projection * chord[axis];
                if (Squared(pole) < .0004f)
                    pole = { 0.f, 0.f, 1.f };
                return Chain.Reach(Root, Add(Knee, shift), Add(Ankle, shift), Ankle, pole) && Squared(Offset(Ankle, Chain.End)) < .000001f;
            }
        };
    }

    Vector3 Posture::Motion::Move(Vector3 point) const noexcept
    {
        return Add(After, Rotation.Apply(Offset(Before, point)));
    }

    void Posture::Motion::Apply(MuzzleTransform& frame) const noexcept
    {
        Place(frame, Rotation, Move(XYZ(frame.Position)));
    }

    std::optional<Posture> Posture::Follow(std::span<MuzzleTransform> pose, std::span<const std::int32_t> joints, Vector3 displacement) noexcept
    {
        displacement[1] = 0.f;
        const float squared = Squared(displacement);
        if (!(squared > .002f * .002f && squared <= .7f * .7f) || joints.size() != WeaponBones::SoldierJoints)
            return std::nullopt;
        std::uint32_t touched = 0;
        for (unsigned i = Pelvis; i < joints.size(); ++i)
        {
            const auto index = static_cast<unsigned>(joints[i]);
            if (index >= pose.size() || index >= WeaponBones::SoldierJoints || (touched & (1u << index)))
                return std::nullopt;
            touched |= 1u << index;
        }
        const auto point = [&](unsigned index)
        {
            return XYZ(pose[joints[index]].Position);
        };

        const float height = point(WeaponBones::Head)[1] - point(Pelvis)[1];
        if (!(height > .24f && height < 1.f))
            return std::nullopt;
        // Let the lumbar links bend under the shoulders. Rolling the thorax with the
        // waist would also tip both hands, the rifle and the muzzle effect off target.
        constexpr std::array Bones = { Pelvis, 3u, 4u, 5u, Thorax, WeaponBones::Neck, WeaponBones::Head };
        constexpr std::array Weight = { .12f, .92f, 1.16f, .85f, .24f, .15f, .09f };
        std::array<Motion, Bones.size()> chain;
        const float distance = std::sqrt(squared);
        const float angle = std::asin(std::min(.62f, .71f * distance / height));
        for (unsigned i = 0; i < chain.size(); ++i)
        {
            auto& section = chain[i];
            const float turn = angle * Weight[i];
            const float along = std::sin(turn) / distance;
            if (!section.Rotation.Fit({ 0.f, 1.f, 0.f }, { displacement[0] * along, std::cos(turn), displacement[2] * along }))
                return std::nullopt;
            section.Before = point(Bones[i]);
            section.After = i ? chain[i - 1].Move(section.Before) : section.Before;
        }

        // Solve the horizontal remainder at the pelvis so head travel follows the
        // requested eye exactly, even when the original animation is asymmetrical.
        auto shift = Offset(chain.back().After, Add(chain.back().Before, displacement));
        shift[1] = 0.f;
        std::array<Footing, 2> feet = {};
        // Load the supporting leg as the hips shift, even when the trailing knee
        // already has enough slack to reach its planted foot.
        float drop = -std::min(.055f, distance * .13f);
        for (unsigned n = 0; n < feet.size(); ++n)
        {
            auto& foot = feet[n];
            const auto i = Thigh + n * 4;
            foot.Hip = point(i);
            foot.Knee = point(i + 1);
            foot.Ankle = point(i + 2);
            foot.Root = Add(chain.front().Move(foot.Hip), shift);
            if (!foot.Lower(drop))
                return std::nullopt;
        }
        for (auto& foot : feet)
            if (!foot.Plant(drop))
                return std::nullopt;
        shift[1] = drop;

        // No writes before both knees and the full chain are known to be valid.
        for (unsigned i = 0; i < chain.size(); ++i)
        {
            auto& section = chain[i];
            section.After = Add(section.After, shift);
            Place(pose[joints[Bones[i]]], section.Rotation, section.After);
        }
        const auto& chest = chain[Thorax - Pelvis];
        for (unsigned i = Thorax + 1; i < WeaponBones::Neck; ++i)
            chest.Apply(pose[joints[i]]);
        for (unsigned n = 0; n < feet.size(); ++n)
        {
            const auto& foot = feet[n];
            const auto i = Thigh + n * 4;
            Place(pose[joints[i]], foot.Chain.Upper, foot.Root);
            Place(pose[joints[i + 1]], foot.Chain.Lower, foot.Chain.Hinge);
        }
        return Posture{ chain.front(), chest, chain.back() };
    }
}
