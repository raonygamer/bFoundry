#include <foundry/ui/debug/WorldRay.hpp>

#include <foundry/black/Display.hpp>
#include <foundry/debug/FreeCamera.hpp>

#include <cmath>
#include <limits>
#include <numeric>

namespace foundry::ui::debug
{
    using black::Vector3;

    std::optional<WorldRay> WorldRay::From(scene::Point point)
    {
        const auto view = foundry::debug::FreeCamera::GetView();
        if (!view)
            return {};
        const auto& camera = black::Display::Get()->Camera;
        if (!camera.Render)
            return {};
        const auto& projection = camera.Render->Projection;
        Vector3 x = {}, y = {};
        for (std::size_t i = 0; i < 3; ++i)
        {
            const auto& axis = projection[i].Direction;
            x[i] = axis[0] - point.X * axis[2];
            y[i] = axis[1] - point.Y * axis[2];
        }
        Vector3 line = { x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0] };
        const auto length = std::hypot(line[0], line[1], line[2]);
        if (!std::isfinite(length) || length < 1.e-6f)
            return {};
        const float sign = std::inner_product(line.begin(), line.end(), view->Forward.begin(), 0.f);
        for (auto& component : line)
            component /= std::copysign(length, sign);
        return WorldRay{ view->Position, line };
    }

    float WorldRay::Hit(const foundry::debug::BoxState& box) const
    {
        constexpr float Miss = std::numeric_limits<float>::infinity();
        const auto& q = box.Orientation;
        float enter = 0.f, exit = Miss;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const auto j = (i + 1) % 3;
            const auto k = (i + 2) % 3;
            Vector3 axis = {};
            axis[i] = 1.f - 2.f * (q[j] * q[j] + q[k] * q[k]);
            axis[j] = 2.f * (q[j] * q[i] + q[k] * q[3]);
            axis[k] = 2.f * (q[k] * q[i] - q[j] * q[3]);
            float start = 0.f;
            for (std::size_t a = 0; a < 3; ++a)
                start += (box.Position[a] - Origin[a]) * axis[a];
            const float speed = std::inner_product(Direction.begin(), Direction.end(), axis.begin(), 0.f);
            if (std::abs(speed) < 1.e-6f)
            {
                if (std::abs(start) > box.Half[i])
                    return Miss;
                continue;
            }
            const float a = (start - box.Half[i]) / speed;
            const float b = (start + box.Half[i]) / speed;
            enter = std::max(enter, std::min(a, b));
            exit = std::min(exit, std::max(a, b));
            if (enter > exit)
                return Miss;
        }
        return enter;
    }

    Vector3 WorldRay::At(float distance) const
    {
        auto point = Origin;
        for (std::size_t i = 0; i < 3; ++i)
            point[i] += Direction[i] * distance;
        return point;
    }
}
