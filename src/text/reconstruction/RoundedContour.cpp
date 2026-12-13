#include <algorithm>
#include <array>
#include <foundry/text/reconstruction/RoundedContour.hpp>
#include <span>

namespace foundry::text
{
    namespace
    {
        /// Unit tangents pointing right, down, left and up in glyph coordinates.
        constexpr std::array<PolygonVertex, 4> Axes = { { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } } };

        /// Quantizes a tangent to its dominant signed axis.
        ///
        /// @param tangent Tangent in glyph coordinates.
        /// @return Index into the four axis directions.
        unsigned Direction(PolygonVertex tangent)
        {
            if (std::abs(tangent.X) >= std::abs(tangent.Y))
                return tangent.X > 0 ? 0 : 2;
            return tangent.Y > 0 ? 1 : 3;
        }

        /// Estimates the local direction from nearby points on both sides.
        ///
        /// @param points Nonempty sampled loop.
        /// @param index Sample where the tangent is needed.
        /// @return Index of the dominant tangent direction.
        unsigned TangentDirection(const Ring& points, std::size_t index)
        {
            const auto count = points.size();
            auto before = (index + count - 1) % count, after = (index + 1) % count;
            for (int i = 0; i < 8 && (points[index] - points[before]).GetLength() < .3; ++i)
                before = (before + count - 1) % count;
            for (int i = 0; i < 8 && (points[after] - points[index]).GetLength() < .3; ++i)
                after = (after + 1) % count;
            return Direction(points[after] - points[before]);
        }

        /// Selects the coordinate perpendicular to the direction of travel.
        ///
        /// @param point Boundary position.
        /// @param dir Direction index.
        /// @return Constant coordinate for an axis-aligned side through the point.
        double Offset(PolygonVertex point, unsigned dir)
        {
            return dir % 2 ? point.X : point.Y;
        }

        /// Statistics of offsets along a potential ledge.
        struct Samples
        {
            double Sum = {},     ///< Sum of perpendicular offsets.
                Squared = {};    ///< Sum of squared offsets.
            unsigned Count = {}; ///< Number of samples accumulated.

            /// Includes another perpendicular offset.
            ///
            /// @param value Offset in texels.
            void Add(double value)
            {
                Sum += value;
                Squared += value * value;
                ++Count;
            }

            /// Averages the accumulated offsets.
            ///
            /// @return Arithmetic mean for a nonempty sample set.
            double GetMean() const
            {
                return Sum / Count;
            }

            /// Measures variation around the mean.
            ///
            /// @return Population standard deviation for a nonempty sample set.
            double GetDeviation() const
            {
                return std::sqrt(std::max(0., Squared / Count - GetMean() * GetMean()));
            }
        };

        /// Short perpendicular step joining two approximately parallel flat runs.
        struct Shoulder
        {
            std::size_t Index;  ///< Split position in the sample range.
            unsigned Direction; ///< Direction of the connecting step.
            double Before,      ///< Mean offset before the step.
                After;          ///< Mean offset after the step.
        };

        /// Looks for two parallel ledges separated by a short return.
        ///
        /// A step often marks a flat stroke ending. A monotone turn already has a tangent arc to represent it.
        ///
        /// @param points Nonempty run of samples along one axis.
        /// @param dir Direction along the run.
        /// @param previous Direction entering the run.
        /// @param next Direction leaving the run.
        /// @return Strongest supported step, or no value for a single run.
        std::optional<Shoulder> FindShoulder(std::span<const PolygonVertex> points, unsigned dir, unsigned previous, unsigned next)
        {
            const auto axis = Axes[dir];
            const double length = (points.back() - points.front()).Dot(axis);
            if (length <= 3.5)
                return {};
            double best = 0;
            std::optional<Shoulder> result;
            for (std::size_t i = 1; i + 1 < points.size(); ++i)
            {
                const double split = (points[i] - points.front()).Dot(axis);
                if (std::min(split, length - split) < 1.2)
                    continue;
                Samples left, right;
                for (std::size_t j = 0; j < points.size(); ++j)
                {
                    const double position = (points[j] - points.front()).Dot(axis);
                    if (std::min(position, length - position) < .28 || std::abs(position - split) < .24)
                        continue;
                    (j < i ? left : right).Add(Offset(points[j], dir));
                }
                if (left.Count < 6 || right.Count < 6)
                    continue;
                const double rise = right.GetMean() - left.GetMean(), height = std::abs(rise);
                // Odd directions turn 0 or 2, even ones 1 or 3, by the rise's sign.
                const unsigned turn = (rise > 0 ? 0u : 2u) + (dir % 2 ? 0u : 1u);
                if (height < .32 || height > 1.3 || turn == previous || turn == next)
                    continue;
                const double a = left.GetDeviation(), b = right.GetDeviation();
                if (std::max(a, b) > .27 * height)
                    continue;
                const double score = height / (.05 + a + b);
                if (score > best)
                {
                    result = Shoulder{ i, turn, left.GetMean(), right.GetMean() };
                    best = score;
                }
            }
            return result;
        }

        /// Selects a robust position for a straight side.
        ///
        /// @param points Nonempty sample range.
        /// @param dir Side direction index.
        /// @return Upper median of the perpendicular coordinates.
        double MedianOffset(std::span<const PolygonVertex> points, unsigned dir)
        {
            std::vector<double> values;
            values.reserve(points.size());
            for (auto point : points)
                values.push_back(Offset(point, dir));
            auto middle = values.begin() + values.size() / 2;
            std::nth_element(values.begin(), middle, values.end());
            return *middle;
        }

        /// Appends a vertex unless it nearly coincides with the previous one.
        ///
        /// @param ring Destination boundary.
        /// @param point Next vertex in traversal order.
        void Append(Ring& ring, PolygonVertex point)
        {
            if (ring.empty() || (ring.back() - point).GetLength() > 1.e-7)
                ring.push_back(point);
        }
    }

    PolygonVertex RoundedContour::Corner(std::size_t index) const
    {
        const auto& side = sides[index];
        const auto& previous = sides[(index + sides.size() - 1) % sides.size()];
        return side.Direction % 2 ? PolygonVertex{ side.Offset, previous.Offset } : PolygonVertex{ previous.Offset, side.Offset };
    }

    std::optional<RoundedContour> RoundedContour::Detect(const Contour& contour)
    {
        auto points = ContourGeometry::Flatten(contour, .12);
        if (points.size() < 8 || points.size() > 2048)
            return {};
        std::vector<unsigned> directions(points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
            directions[i] = TangentDirection(points, i);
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
            if (auto step = FindShoulder(run, dir, previous, next))
            {
                const auto point = run[step->Index];
                model.sides.push_back({ dir, step->Before });
                model.sides.push_back({ step->Direction, Offset(point, step->Direction) });
                model.sides.push_back({ dir, step->After });
                joins.insert(joins.end(), { point, point });
            }
            else
                model.sides.push_back({ dir, MedianOffset(run, dir) });
            first = end;
        }
        const auto count = model.sides.size();
        if (count < 4 || count > 40)
            return {};
        for (std::size_t i = 0; i < count; ++i)
        {
            auto& side = model.sides[i];
            if (side.Direction % 2 == model.sides[(i + count - 1) % count].Direction % 2)
                return {};
            const double radius = std::max(.2, (joins[i] - model.Corner(i)).GetLength() * 2.8);
            side.IncomingRadius = side.OutgoingRadius = radius;
        }
        return model;
    }

    bool RoundedContour::Render(Contour& contour, Ring& boundary) const
    {
        contour.clear();
        boundary.clear();
        const auto count = sides.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto previous = (i + count - 1) % count, next = (i + 1) % count;
            const auto& side = sides[i];
            const auto tip = Corner(i), in = Axes[sides[previous].Direction], out = Axes[side.Direction];
            const double previousLength = (tip - Corner(previous)).Dot(in), length = (Corner(next) - tip).Dot(out);
            if (std::min(previousLength, length) < .05)
                return false;
            // Adjacent fillets may meet tangentially but cannot cross on their shared side.
            const double before = side.IncomingRadius * std::min(1., previousLength / std::max(.0001, sides[previous].OutgoingRadius + side.IncomingRadius));
            const double after = side.OutgoingRadius * std::min(1., length / std::max(.0001, sides[next].IncomingRadius + side.OutgoingRadius));
            if (std::min(before, after) < .06)
            {
                contour.push_back({ tip.X, tip.Y, true });
                Append(boundary, tip);
                continue;
            }
            const auto a = tip - in * before, b = tip + out * after;
            contour.push_back({ a.X, a.Y, true });
            contour.push_back({ tip.X, tip.Y, false });
            contour.push_back({ b.X, b.Y, true });
            Append(boundary, a);
            const int steps = std::max(2, int(std::ceil(std::sqrt((a - tip * 2 + b).GetLength() / .06))));
            for (int j = 1; j <= steps; ++j)
            {
                const double t = double(j) / steps, s = 1. - t;
                Append(boundary, a * (s * s) + tip * (2 * s * t) + b * (t * t));
            }
        }
        if (boundary.size() > 1 && (boundary.back() - boundary.front()).GetLength() < 1.e-7)
            boundary.pop_back();
        return boundary.size() >= 3;
    }
}
