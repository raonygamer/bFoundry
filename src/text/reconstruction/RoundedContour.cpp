#include <algorithm>
#include <array>
#include <foundry/text/reconstruction/RoundedContour.hpp>
#include <span>

namespace foundry::text
{
    namespace
    {
        constexpr std::array<PolygonVertex, 4> Axes = { { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } } };

        unsigned direction(PolygonVertex tangent)
        {
            if (std::abs(tangent.X) >= std::abs(tangent.Y))
                return tangent.X > 0 ? 0 : 2;
            return tangent.Y > 0 ? 1 : 3;
        }

        unsigned tangentDirection(const Ring& points, std::size_t index)
        {
            const auto count = points.size();
            auto before = (index + count - 1) % count, after = (index + 1) % count;
            for (int i = 0; i < 8 && (points[index] - points[before]).length() < .3; ++i)
                before = (before + count - 1) % count;
            for (int i = 0; i < 8 && (points[after] - points[index]).length() < .3; ++i)
                after = (after + 1) % count;
            return direction(points[after] - points[before]);
        }

        double offset(PolygonVertex point, unsigned dir)
        {
            return dir % 2 ? point.X : point.Y;
        }

        struct Samples
        {
            double Sum = {}, Squared = {};
            unsigned Count = {};

            void add(double value)
            {
                Sum += value;
                Squared += value * value;
                ++Count;
            }

            double mean() const
            {
                return Sum / Count;
            }

            double deviation() const
            {
                return std::sqrt(std::max(0., Squared / Count - mean() * mean()));
            }
        };

        struct Shoulder
        {
            std::size_t Index;
            unsigned Direction;
            double Before, After;
        };

        // Two parallel ledges separated by a short return often identify a flat
        // stroke ending. A monotone turn already has a tangent arc to represent it.
        std::optional<Shoulder> findShoulder(std::span<const PolygonVertex> points, unsigned dir, unsigned previous, unsigned next)
        {
            const auto axis = Axes[dir];
            const double length = (points.back() - points.front()).dot(axis);
            if (length <= 3.5)
                return {};
            double best = 0;
            std::optional<Shoulder> result;
            for (std::size_t i = 1; i + 1 < points.size(); ++i)
            {
                const double split = (points[i] - points.front()).dot(axis);
                if (std::min(split, length - split) < 1.2)
                    continue;
                Samples left, right;
                for (std::size_t j = 0; j < points.size(); ++j)
                {
                    const double position = (points[j] - points.front()).dot(axis);
                    if (std::min(position, length - position) < .28 || std::abs(position - split) < .24)
                        continue;
                    (j < i ? left : right).add(offset(points[j], dir));
                }
                if (left.Count < 6 || right.Count < 6)
                    continue;
                const double rise = right.mean() - left.mean(), height = std::abs(rise);
                // Odd directions turn 0 or 2, even ones 1 or 3, by the rise's sign.
                const unsigned turn = (rise > 0 ? 0u : 2u) + (dir % 2 ? 0u : 1u);
                if (height < .32 || height > 1.3 || turn == previous || turn == next)
                    continue;
                const double a = left.deviation(), b = right.deviation();
                if (std::max(a, b) > .27 * height)
                    continue;
                const double score = height / (.05 + a + b);
                if (score > best)
                {
                    result = Shoulder{ i, turn, left.mean(), right.mean() };
                    best = score;
                }
            }
            return result;
        }

        double medianOffset(std::span<const PolygonVertex> points, unsigned dir)
        {
            std::vector<double> values;
            values.reserve(points.size());
            for (auto point : points)
                values.push_back(offset(point, dir));
            auto middle = values.begin() + values.size() / 2;
            std::nth_element(values.begin(), middle, values.end());
            return *middle;
        }

        void append(Ring& ring, PolygonVertex point)
        {
            if (ring.empty() || (ring.back() - point).length() > 1.e-7)
                ring.push_back(point);
        }
    }

    PolygonVertex RoundedContour::corner(std::size_t index) const
    {
        const auto& side = m_Sides[index];
        const auto& previous = m_Sides[(index + m_Sides.size() - 1) % m_Sides.size()];
        return side.Direction % 2 ? PolygonVertex{ side.Offset, previous.Offset } : PolygonVertex{ previous.Offset, side.Offset };
    }

    std::optional<RoundedContour> RoundedContour::detect(const Contour& contour)
    {
        auto points = ContourGeometry::flatten(contour, .12);
        if (points.size() < 8 || points.size() > 2048)
            return {};
        std::vector<unsigned> directions(points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
            directions[i] = tangentDirection(points, i);
        const auto start = std::find_if(directions.begin(), directions.end(), [&](unsigned d)
        {
            return d != directions.back();
        });
        if (start == directions.end())
            return {};
        std::rotate(points.begin(), points.begin() + (start - directions.begin()), points.end());
        std::rotate(directions.begin(), start, directions.end());

        RoundedContour model;
        std::vector<PolygonVertex> joins;
        for (std::size_t first = 0; first < points.size();)
        {
            const auto dir = directions[first];
            std::size_t end = first + 1;
            while (end < points.size() && directions[end] == dir) ++end;
            if (end - first < 2)
                return {};
            const auto run = std::span(points).subspan(first, end - first);
            const auto previous = directions[(first + points.size() - 1) % points.size()], next = directions[end % points.size()];
            joins.push_back(run.front());
            if (auto step = findShoulder(run, dir, previous, next))
            {
                const auto point = run[step->Index];
                model.m_Sides.push_back({ dir, step->Before });
                model.m_Sides.push_back({ step->Direction, offset(point, step->Direction) });
                model.m_Sides.push_back({ dir, step->After });
                joins.insert(joins.end(), { point, point });
            }
            else
                model.m_Sides.push_back({ dir, medianOffset(run, dir) });
            first = end;
        }
        const auto count = model.m_Sides.size();
        if (count < 4 || count > 40)
            return {};
        for (std::size_t i = 0; i < count; ++i)
        {
            auto& side = model.m_Sides[i];
            if (side.Direction % 2 == model.m_Sides[(i + count - 1) % count].Direction % 2)
                return {};
            const double radius = std::max(.2, (joins[i] - model.corner(i)).length() * 2.8);
            side.IncomingRadius = side.OutgoingRadius = radius;
        }
        return model;
    }

    bool RoundedContour::render(Contour& contour, Ring& boundary) const
    {
        contour.clear();
        boundary.clear();
        const auto count = m_Sides.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto previous = (i + count - 1) % count, next = (i + 1) % count;
            const auto& side = m_Sides[i];
            const auto tip = corner(i), in = Axes[m_Sides[previous].Direction], out = Axes[side.Direction];
            const double previousLength = (tip - corner(previous)).dot(in), length = (corner(next) - tip).dot(out);
            if (std::min(previousLength, length) < .05)
                return false;
            // Adjacent fillets may meet tangentially but cannot cross on their shared side.
            const double before = side.IncomingRadius * std::min(1., previousLength / std::max(.0001, m_Sides[previous].OutgoingRadius + side.IncomingRadius));
            const double after = side.OutgoingRadius * std::min(1., length / std::max(.0001, m_Sides[next].IncomingRadius + side.OutgoingRadius));
            if (std::min(before, after) < .06)
            {
                contour.push_back({ tip.X, tip.Y, true });
                append(boundary, tip);
                continue;
            }
            const auto a = tip - in * before, b = tip + out * after;
            contour.push_back({ a.X, a.Y, true });
            contour.push_back({ tip.X, tip.Y, false });
            contour.push_back({ b.X, b.Y, true });
            append(boundary, a);
            const int steps = std::max(2, int(std::ceil(std::sqrt((a - tip * 2 + b).length() / .06))));
            for (int j = 1; j <= steps; ++j)
            {
                const double t = double(j) / steps, s = 1. - t;
                append(boundary, a * (s * s) + tip * (2 * s * t) + b * (t * t));
            }
        }
        if (boundary.size() > 1 && (boundary.back() - boundary.front()).length() < 1.e-7)
            boundary.pop_back();
        return boundary.size() >= 3;
    }
}
