#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

namespace foundry::ui::scene
{
    /// Corners of one closed outline in order, in either direction. The last joins the first.
    using Contour = std::vector<Point>;

    /// Approximates an ellipse closely enough for a canvas shown at twice its units.
    ///
    /// @param centre Middle of the ellipse.
    /// @param radii Half its extent on each axis, positive.
    /// @return Its outline.
    FOUNDRY_API Contour Ellipse(Point centre, Point radii);

    /// Rounds every corner of an outline by the same radius, less where an edge is too short for it.
    ///
    /// @param corners Outline with sharp corners.
    /// @param radius Distance from a corner at which its curve starts, zero to leave it as it is.
    /// @return The outline with each corner replaced by a curve.
    FOUNDRY_API Contour Rounded(const Contour& corners, float radius);

    /// Outlines a line of constant width with mitred joints.
    ///
    /// @param points Middle of the line, at least two points apart from each other.
    /// @param width Extent across the line.
    /// @param closed Whether the last point joins the first.
    /// @return One contour for an open line. For a closed one its two sides, which a Path fills between.
    FOUNDRY_API std::vector<Contour> Stroke(std::span<const Point> points, float width, bool closed = false);

    /// A filled figure of straight edges, drawn with smooth edges at any scale.
    ///
    /// It is triangulated once, so keep and share a path rather than make it again to draw it.
    class FOUNDRY_API Path
    {
    public:
        /// One corner of a triangle ready to draw.
        struct Vertex
        {
            Point Position;       ///< Where it is after the transform.
            float Coverage = 1.f; ///< Share of the colour's opacity: one inside, zero past the edge.
        };

        /// Makes a path that draws nothing.
        Path() = default;
        /// Fills the area inside an odd number of contours.
        ///
        /// @param outlines Contours that do not cross themselves or each other. One inside another is a hole in it,
        ///        one inside a hole is filled again. Those with fewer than three corners are left out.
        /// @param feather Distance from its edges over which the figure fades in, in its units, for glows and soft
        ///        shadows. At most the distance to the middle of its narrowest part, zero for smooth but sharp edges.
        explicit Path(std::vector<Contour> outlines, float feather = 0.f);
        /// Fills one outline.
        ///
        /// @param corners Its corners in order.
        Path(std::initializer_list<Point> corners);

        /// @return Whether it draws nothing.
        bool IsEmpty() const noexcept
        {
            return triangles.empty();
        }

        /// @return The smallest rectangle around its corners, empty for an empty path.
        Rect GetBounds() const noexcept;

        /// Appends its triangles, their edges fading over one unit after the transform or the figure's own feather.
        ///
        /// @param transform From the path's units to pixels, so that the fade is one pixel wide.
        /// @param vertices Receives three vertices for each triangle.
        void Tessellate(const Affine& transform, std::vector<Vertex>& vertices) const;

    private:
        /// Splits one filled outline and its holes into triangles.
        ///
        /// @param outer Index in starts of the outline.
        /// @param holes Indices of the outlines directly inside it.
        void Fill(std::size_t outer, std::span<const std::size_t> holes);

        /// @param contour Index in starts.
        /// @return Its corners' indices, the first and the one after the last.
        std::array<std::uint32_t, 2> Range(std::size_t contour) const noexcept
        {
            return { starts[contour], contour + 1 < starts.size() ? starts[contour + 1] : static_cast<std::uint32_t>(points.size()) };
        }

        std::vector<Point> points;            ///< Corners of all contours, with the filled side on the same hand along every one.
        std::vector<std::uint32_t> starts;    ///< First corner of each contour.
        std::vector<std::uint32_t> triangles; ///< Three corners for each triangle.
        float softness = 0.f;                 ///< Extent of the fade inside the edges, in the path's units.
    };
}
