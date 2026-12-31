#include <foundry/ui/scene/Path.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>
#include <utility>

namespace foundry::ui::scene
{
    /// Plane geometry with y down. A contour with a positive area has what it encloses on its right.
    namespace
    {
        constexpr float Tolerance = 0.05f;  ///< Farthest a flattened curve strays from the true one, in units.
        constexpr float LongestMitre = 4.f; ///< Limit on a joint's reach, as a multiple of half the width.
        constexpr float SameCorner = 1e-5f; ///< Distance between corners that are one, as a share of the outline's extent.

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Their cross product, positive where @p b turns right from @p a on the screen.
        float Cross(Point a, Point b) noexcept
        {
            return a.X * b.Y - a.Y * b.X;
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Their dot product.
        float Dot(Point a, Point b) noexcept
        {
            return a.X * b.X + a.Y * b.Y;
        }

        /// @param vector Any vector.
        /// @return It at length one, or zero where it has none.
        Point Normalized(Point vector) noexcept
        {
            const float length = std::hypot(vector.X, vector.Y);
            return length > 0.f ? vector * (1.f / length) : Point();
        }

        /// @param contour Closed outline.
        /// @return Twice its signed area.
        float Area(std::span<const Point> contour) noexcept
        {
            float area = 0.f;
            for (std::size_t i = 0, last = contour.size() - 1; i < contour.size(); last = i++)
                area += Cross(contour[last], contour[i]);
            return area;
        }

        /// Merges neighbours too close for the edge between them to have a direction, as two rounded corners leave
        /// where they meet.
        ///
        /// @param contour Closed outline to change.
        void MergeCorners(Contour& contour)
        {
            if (contour.empty())
                return;
            const auto [left, right] = std::ranges::minmax(contour, {}, &Point::X);
            const auto [top, bottom] = std::ranges::minmax(contour, {}, &Point::Y);
            const float least = std::max(right.X - left.X, bottom.Y - top.Y) * SameCorner;
            const auto same = [least](Point a, Point b)
            {
                return std::hypot(a.X - b.X, a.Y - b.Y) <= least;
            };
            contour.erase(std::ranges::unique(contour, same).begin(), contour.end());
            while (contour.size() > 1 && same(contour.front(), contour.back()))
                contour.pop_back();
        }

        /// @param contour Closed outline.
        /// @param point Point off its edges.
        /// @return Whether the outline goes around the point.
        bool Encloses(std::span<const Point> contour, Point point) noexcept
        {
            bool inside = false;
            for (std::size_t i = 0, last = contour.size() - 1; i < contour.size(); last = i++)
            {
                const Point a = contour[i], b = contour[last];
                if ((a.Y > point.Y) != (b.Y > point.Y) && point.X < (b.X - a.X) * (point.Y - a.Y) / (b.Y - a.Y) + a.X)
                    inside = !inside;
            }
            return inside;
        }

        /// @param a First corner of a triangle with a positive area.
        /// @param b Second corner.
        /// @param c Third corner.
        /// @param point Any point.
        /// @return Whether the point is in the triangle or on its edges.
        bool Covers(Point a, Point b, Point c, Point point) noexcept
        {
            return Cross(b - a, point - a) >= 0.f && Cross(c - b, point - b) >= 0.f && Cross(a - c, point - c) >= 0.f;
        }

        /// @param radius Radius of an arc in units.
        /// @param angle Its angle in radians.
        /// @return Straight pieces to draw it with.
        std::size_t Pieces(float radius, float angle) noexcept
        {
            const float step = 2.f * std::acos(std::max(0.f, 1.f - Tolerance / std::max(radius, Tolerance)));
            return static_cast<std::size_t>(std::clamp(std::ceil(std::abs(angle) / std::max(step, 0.01f)), 1.f, 128.f));
        }

        /// @param before Unit direction of the edge that ends at a corner.
        /// @param after Unit direction of the edge that starts there.
        /// @return How far the corner moves for both edges to move one unit to their left, within LongestMitre.
        Point Mitre(Point before, Point after) noexcept
        {
            const Point left = { before.Y, -before.X }, next = { after.Y, -after.X };
            const Point sum = left + next;
            const float share = 1.f + Dot(left, next);
            // Edges that double back have no mitre. The corner stays on the first one's side.
            if (share < 2.f / (LongestMitre * LongestMitre))
                return left;
            return sum * (1.f / share);
        }

        /// Tells which way a corner faces. Outlines joined by a bridge pass its ends twice, once on each side.
        ///
        /// @param before Corner before it on an outline with a positive area.
        /// @param corner Corner to look from.
        /// @param after Corner after it.
        /// @param point Any point.
        /// @return Whether the way to the point starts inside the outline.
        bool Faces(Point before, Point corner, Point after, Point point) noexcept
        {
            const bool behind = Cross(corner - before, point - corner) >= 0.f, ahead = Cross(after - corner, point - corner) >= 0.f;
            return Cross(corner - before, after - corner) >= 0.f ? behind && ahead : behind || ahead;
        }

        /// Joins a hole to the outline around it, so that both are one outline touching itself.
        ///
        /// @param points Corners by index.
        /// @param ring Outline with a positive area, given the hole's corners.
        /// @param hole Hole's corners with a negative area.
        void Bridge(std::span<const Point> points, std::vector<std::uint32_t>& ring, std::span<const std::uint32_t> hole)
        {
            const auto rightmost = std::ranges::max_element(hole, {}, [&](std::uint32_t index)
            {
                return points[index].X;
            });
            const Point from = points[*rightmost];
            // The nearest edge to the right of the hole's rightmost corner.
            float nearest = std::numeric_limits<float>::max();
            std::size_t seen = ring.size();
            for (std::size_t i = 0; i < ring.size(); ++i)
            {
                const Point a = points[ring[i]], b = points[ring[(i + 1) % ring.size()]];
                if ((a.Y > from.Y) == (b.Y > from.Y))
                    continue;
                const float x = a.X + (b.X - a.X) * (from.Y - a.Y) / (b.Y - a.Y);
                if (x >= from.X && x < nearest)
                {
                    nearest = x;
                    seen = a.X > b.X ? i : (i + 1) % ring.size();
                }
            }
            if (seen == ring.size())
                return;
            // Corners between the two may hide that edge's end. The one closest to the ray's direction does not.
            const Point hit = { nearest, from.Y };
            Point a = from, b = hit, c = points[ring[seen]];
            if (Cross(b - a, c - a) < 0.f)
                std::swap(b, c);
            float straightest = std::numeric_limits<float>::max();
            std::size_t target = seen;
            for (std::size_t i = 0; i < ring.size(); ++i)
            {
                const Point corner = points[ring[i]];
                if (corner.X <= from.X || !Covers(a, b, c, corner) || !Faces(points[ring[(i + ring.size() - 1) % ring.size()]], corner, points[ring[(i + 1) % ring.size()]], from))
                    continue;
                const float slope = std::abs(corner.Y - from.Y) / (corner.X - from.X);
                if (slope < straightest || (slope == straightest && corner.X < points[ring[target]].X))
                {
                    straightest = slope;
                    target = i;
                }
            }
            std::vector<std::uint32_t> joined(hole.begin(), hole.end());
            std::ranges::rotate(joined, joined.begin() + (rightmost - hole.begin()));
            joined.push_back(joined.front());
            joined.push_back(ring[target]);
            ring.insert(ring.begin() + static_cast<std::ptrdiff_t>(target) + 1, joined.begin(), joined.end());
        }
    }

    Contour Ellipse(Point centre, Point radii)
    {
        constexpr float Turn = 2.f * std::numbers::pi_v<float>;
        const std::size_t count = std::max<std::size_t>(Pieces(std::max(radii.X, radii.Y), Turn), 8);
        Contour outline;
        outline.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            const float angle = Turn * static_cast<float>(i) / static_cast<float>(count);
            outline.push_back(centre + Point{ std::cos(angle) * radii.X, std::sin(angle) * radii.Y });
        }
        return outline;
    }

    Contour Rounded(const Contour& corners, float radius)
    {
        if (radius <= 0.f || corners.size() < 3)
            return corners;
        Contour outline;
        for (std::size_t i = 0; i < corners.size(); ++i)
        {
            const Point corner = corners[i];
            const Point back = corners[(i + corners.size() - 1) % corners.size()] - corner;
            const Point ahead = corners[(i + 1) % corners.size()] - corner;
            const float reach = std::min({ radius, std::hypot(back.X, back.Y) * 0.5f, std::hypot(ahead.X, ahead.Y) * 0.5f });
            const Point from = corner + Normalized(back) * reach, to = corner + Normalized(ahead) * reach;
            const std::size_t count = Pieces(reach, std::numbers::pi_v<float> / 2.f) + 1;
            for (std::size_t piece = 0; piece <= count; ++piece)
            {
                const float t = static_cast<float>(piece) / static_cast<float>(count);
                outline.push_back(from * ((1.f - t) * (1.f - t)) + corner * (2.f * t * (1.f - t)) + to * (t * t));
            }
        }
        return outline;
    }

    std::vector<Contour> Stroke(std::span<const Point> points, float width, bool closed)
    {
        const std::size_t count = points.size();
        if (count < 2 || width <= 0.f)
            return {};
        Contour left, right;
        for (std::size_t i = 0; i < count; ++i)
        {
            const Point before = Normalized(points[i] - points[(i + count - 1) % count]);
            const Point after = Normalized(points[(i + 1) % count] - points[i]);
            const bool first = !closed && i == 0, last = !closed && i + 1 == count;
            const Point out = Mitre(first ? after : before, last ? before : after) * (width * 0.5f);
            left.push_back(points[i] + out);
            right.push_back(points[i] - out);
        }
        if (closed)
            return { std::move(left), std::move(right) };
        left.insert(left.end(), right.rbegin(), right.rend());
        return { std::move(left) };
    }

    Path::Path(std::initializer_list<Point> corners) :
        Path(std::vector<Contour>{ Contour(corners) })
    {
    }

    Path::Path(std::vector<Contour> outlines, float feather) :
        softness(std::max(feather, 0.f))
    {
        std::ranges::for_each(outlines, MergeCorners);
        std::erase_if(outlines, [](const Contour& contour)
        {
            return contour.size() < 3 || Area(contour) == 0.f;
        });
        // How many others are around each tells what is filled from what is a hole.
        std::vector<std::size_t> depths(outlines.size());
        for (std::size_t i = 0; i < outlines.size(); ++i)
        {
            for (std::size_t other = 0; other < outlines.size(); ++other)
                depths[i] += other != i && Encloses(outlines[other], outlines[i].front());
            if ((Area(outlines[i]) > 0.f) != (depths[i] % 2 == 0))
                std::ranges::reverse(outlines[i]);
            starts.push_back(static_cast<std::uint32_t>(points.size()));
            points.insert(points.end(), outlines[i].begin(), outlines[i].end());
        }
        for (std::size_t i = 0; i < outlines.size(); ++i)
        {
            if (depths[i] % 2)
                continue;
            std::vector<std::size_t> holes;
            for (std::size_t other = 0; other < outlines.size(); ++other)
            {
                if (depths[other] == depths[i] + 1 && Encloses(outlines[i], outlines[other].front()))
                    holes.push_back(other);
            }
            Fill(i, holes);
        }
    }

    Rect Path::GetBounds() const noexcept
    {
        if (points.empty())
            return {};
        const auto [left, right] = std::ranges::minmax(points, {}, &Point::X);
        const auto [top, bottom] = std::ranges::minmax(points, {}, &Point::Y);
        return { left.X, top.Y, right.X - left.X, bottom.Y - top.Y };
    }

    void Path::Fill(std::size_t outer, std::span<const std::size_t> holes)
    {
        const auto indices = [this](std::size_t contour)
        {
            const auto [first, last] = Range(contour);
            std::vector<std::uint32_t> list(last - first);
            std::iota(list.begin(), list.end(), first);
            return list;
        };
        std::vector<std::uint32_t> ring = indices(outer);
        std::vector<std::vector<std::uint32_t>> inside;
        for (const std::size_t hole : holes)
            inside.push_back(indices(hole));
        // From the right, so that no bridge crosses a hole still to be joined.
        std::ranges::sort(inside, std::ranges::greater(), [this](const std::vector<std::uint32_t>& hole)
        {
            return std::ranges::max(hole, {}, [this](std::uint32_t index)
            {
                return points[index].X;
            });
        });
        for (const auto& hole : inside)
            Bridge(points, ring, hole);

        // Ears are cut off until a triangle is left. Where rounding leaves none, the flattest corner goes.
        while (ring.size() > 2)
        {
            const std::size_t count = ring.size();
            std::size_t ear = count, flattest = 0;
            float least = std::numeric_limits<float>::max();
            for (std::size_t i = 0; i < count && ear == count; ++i)
            {
                const Point a = points[ring[(i + count - 1) % count]], b = points[ring[i]], c = points[ring[(i + 1) % count]];
                const float turn = Cross(b - a, c - b);
                if (std::abs(turn) < least)
                {
                    least = std::abs(turn);
                    flattest = i;
                }
                if (turn <= 0.f)
                    continue;
                const bool clear = std::ranges::none_of(ring, [&](std::uint32_t index)
                {
                    const Point point = points[index];
                    return point != a && point != b && point != c && Covers(a, b, c, point);
                });
                if (clear)
                    ear = i;
            }
            const bool found = ear != count;
            if (!found)
                ear = flattest;
            if (found)
                triangles.insert(triangles.end(), { ring[(ear + count - 1) % count], ring[ear], ring[(ear + 1) % count] });
            ring.erase(ring.begin() + static_cast<std::ptrdiff_t>(ear));
        }
    }

    void Path::Tessellate(const Affine& transform, std::vector<Vertex>& vertices) const
    {
        if (triangles.empty())
            return;
        // A mirroring transform puts the filled side on the other hand.
        const float hand = transform.A * transform.D - transform.B * transform.C < 0.f ? -1.f : 1.f;
        const float inset = std::max(softness * transform.GetUniformScale(), 0.5f);
        std::vector<Point> inner(points.size()), outer(points.size());
        for (std::size_t contour = 0; contour < starts.size(); ++contour)
        {
            const auto [first, last] = Range(contour);
            const std::uint32_t count = last - first;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const Point at = transform.Apply(points[first + i]);
                const Point before = Normalized(at - transform.Apply(points[first + (i + count - 1) % count]));
                const Point after = Normalized(transform.Apply(points[first + (i + 1) % count]) - at);
                const Point out = Mitre(before, after) * hand;
                inner[first + i] = at - out * inset;
                outer[first + i] = at + out * 0.5f;
            }
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const std::uint32_t from = first + i, to = first + (i + 1) % count;
                vertices.insert(vertices.end(), { { inner[from], 1.f }, { outer[from], 0.f }, { outer[to], 0.f }, { inner[from], 1.f }, { outer[to], 0.f }, { inner[to], 1.f } });
            }
        }
        for (const std::uint32_t index : triangles)
            vertices.push_back({ inner[index], 1.f });
    }
}
