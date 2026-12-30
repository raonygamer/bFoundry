#include <foundry/game/Kinematics.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::game
{
    using black::Vector3;

    namespace
    {
        /// @param a First vector.
        /// @param b Second vector.
        /// @return First minus second.
        Vector3 Subtract(Vector3 a, Vector3 b) noexcept
        {
            return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        }

        /// @param a Origin.
        /// @param b Direction.
        /// @param scale Signed scale.
        /// @return Origin plus the scaled direction.
        Vector3 Offset(Vector3 a, Vector3 b, float scale) noexcept
        {
            return { a[0] + b[0] * scale, a[1] + b[1] * scale, a[2] + b[2] * scale };
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Scalar product.
        float Dot(Vector3 a, Vector3 b) noexcept
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Perpendicular scaled by the signed area.
        Vector3 Cross(Vector3 a, Vector3 b) noexcept
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }
    }

    bool Swing::Fit(Vector3 from, Vector3 to) noexcept
    {
        const float product = std::sqrt(Dot(from, from) * Dot(to, to));
        if (!(product > .00001f && product < 4.f))
            return false;
        const float denominator = 1.f + Dot(from, to) / product;
        if (!(denominator > .0001f))
            return false;
        cross = Offset({}, Cross(from, to), 1.f / product);
        factor = 1.f / denominator;
        return true;
    }

    Vector3 Swing::Apply(Vector3 axis) const noexcept
    {
        const auto delta = Cross(cross, axis);
        return Offset(Offset(axis, delta, 1.f), Cross(cross, delta), factor);
    }

    bool Limb::Reach(Vector3 root, Vector3 hinge, Vector3 end, Vector3 destination, Vector3 pole) noexcept
    {
        const auto upper = Subtract(hinge, root);
        const auto lower = Subtract(end, hinge);
        const float a = std::sqrt(Dot(upper, upper));
        const float b = std::sqrt(Dot(lower, lower));
        const auto chord = Subtract(destination, root);
        const float wanted = std::sqrt(Dot(chord, chord));
        if (!(a > .05f && a < .65f && b > .05f && b < .65f && wanted > .001f && wanted < 3.f))
            return false;
        // Keep a little bend at full reach. A straight limb changes the hinge
        // plane discontinuously when the weapon crosses the reach boundary.
        const float distance = std::clamp(wanted, std::abs(a - b) + .012f, a + b - .006f);
        const auto direction = Offset({}, chord, 1.f / wanted);
        const float along = (a * a - b * b + distance * distance) / (2.f * distance);
        auto bend = Offset(pole, direction, -Dot(pole, direction));
        if (Dot(bend, bend) < .0001f)
            bend = Offset(upper, direction, -Dot(upper, direction));
        const float length = Dot(bend, bend);
        if (!(length > .00001f))
            return false;
        End = Offset(root, direction, distance);
        Hinge = Offset(Offset(root, direction, along), bend, std::sqrt(std::max(0.f, a * a - along * along) / length));
        return Upper.Fit(upper, Subtract(Hinge, root)) && Lower.Fit(lower, Subtract(End, Hinge));
    }
}
