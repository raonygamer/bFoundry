#include <foundry/ui/scene/Path.hpp>

#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

/// Triangulation and edge coverage of scene figures.
namespace
{
    using foundry::ui::scene::Affine;
    using foundry::ui::scene::Contour;
    using foundry::ui::scene::Ellipse;
    using foundry::ui::scene::Path;
    using foundry::ui::scene::Point;
    using foundry::ui::scene::Rounded;
    using foundry::ui::scene::Stroke;
    using runner::tests::Suite;

    /// @param path Figure to integrate.
    /// @param transform Placement in pixels.
    /// @return Its area weighted by coverage, which edge fades leave as it is.
    float Covered(const Path& path, const Affine& transform = {})
    {
        std::vector<Path::Vertex> vertices;
        path.Tessellate(transform, vertices);
        RUNNER_CHECK(vertices.size() % 3 == 0);
        float area = 0.f;
        for (std::size_t i = 0; i + 2 < vertices.size(); i += 3)
        {
            const Point a = vertices[i].Position, b = vertices[i + 1].Position, c = vertices[i + 2].Position;
            const float share = (vertices[i].Coverage + vertices[i + 1].Coverage + vertices[i + 2].Coverage) / 3.f;
            area += std::abs((b.X - a.X) * (c.Y - a.Y) - (b.Y - a.Y) * (c.X - a.X)) * 0.5f * share;
        }
        return area;
    }

    /// @param value Measured area.
    /// @param expected True area.
    /// @param share Allowed error as a share of the true one.
    /// @return Whether they agree.
    bool Near(float value, float expected, float share = 0.01f)
    {
        return std::abs(value - expected) <= expected * share;
    }

    /// Convex, concave and either winding all fill what they enclose once.
    void Areas()
    {
        RUNNER_CHECK(Path().IsEmpty() && Path({ { 0, 0 }, { 1, 0 } }).IsEmpty());
        RUNNER_CHECK(Near(Covered(Path({ { 0, 0 }, { 100, 0 }, { 100, 50 }, { 0, 50 } })), 5000.f));
        RUNNER_CHECK(Near(Covered(Path({ { 0, 50 }, { 100, 50 }, { 100, 0 }, { 0, 0 } })), 5000.f));
        // An outline with two notches and a slanted end, as a HUD panel's.
        const Path panel({ { 0, 10 }, { 40, 10 }, { 50, 20 }, { 90, 20 }, { 100, 10 }, { 200, 10 }, { 200, 60 }, { 170, 90 }, { 0, 90 } });
        const float area = 200.f * 80.f - (10.f * 10.f + 40.f * 10.f) - 30.f * 30.f * 0.5f;
        RUNNER_CHECK(Near(Covered(panel), area));
        // Mirrored and scaled down, the fade stays outside of what is filled.
        RUNNER_CHECK(Near(Covered(panel, { -0.5f, 0.f, 0.f, 0.5f, 300.f, 0.f }), area * 0.25f));
        const auto bounds = panel.GetBounds();
        RUNNER_CHECK(bounds.X == 0.f && bounds.Y == 10.f && bounds.Width == 200.f && bounds.Height == 80.f);
    }

    /// Holes stay open, and what is inside a hole is filled again.
    void Holes()
    {
        const Contour square = { { 0, 0 }, { 100, 0 }, { 100, 100 }, { 0, 100 } };
        const Contour left = { { 10, 10 }, { 40, 10 }, { 40, 90 }, { 10, 90 } };
        const Contour right = { { 60, 20 }, { 90, 20 }, { 90, 80 }, { 60, 80 } };
        const Contour island = { { 20, 20 }, { 30, 20 }, { 30, 80 }, { 20, 80 } };
        RUNNER_CHECK(Near(Covered(Path(std::vector{ square, left, right })), 10000.f - 2400.f - 1800.f));
        RUNNER_CHECK(Near(Covered(Path(std::vector{ island, right, left, square })), 10000.f - 2400.f - 1800.f + 600.f));
        // Holes in a row and in a grid, whose bridges start from corners other bridges already use.
        std::vector<Contour> grid = { square };
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column)
            {
                const float x = 5.f + 24.f * static_cast<float>(column), y = 5.f + 32.f * static_cast<float>(row);
                grid.push_back({ { x, y }, { x + 16.f, y }, { x + 16.f, y + 20.f }, { x, y + 20.f } });
            }
        RUNNER_CHECK(Near(Covered(Path(grid)), 10000.f - 12.f * 320.f));
        const Path ring(std::vector{ Ellipse({ 50, 50 }, { 40, 40 }), Ellipse({ 50, 50 }, { 20, 20 }) });
        RUNNER_CHECK(Near(Covered(ring), 3.14159f * (1600.f - 400.f), 0.02f));
    }

    /// Lines keep their width around joints, open or closed.
    void Lines()
    {
        const std::vector<Point> bent = { { 0, 0 }, { 100, 0 }, { 100, 100 } };
        RUNNER_CHECK(Near(Covered(Path(Stroke(bent, 6.f))), 1200.f, 0.02f));
        const std::vector<Point> box = { { 0, 0 }, { 100, 0 }, { 100, 100 }, { 0, 100 } };
        RUNNER_CHECK(Near(Covered(Path(Stroke(box, 6.f, true))), 2400.f));
        RUNNER_CHECK(Stroke(std::vector<Point>{ { 0, 0 } }, 6.f).empty());
        const Contour corners = { { 0, 0 }, { 100, 0 }, { 100, 100 }, { 0, 100 } };
        const float rounded = Covered(Path(std::vector<Contour>{ Rounded(corners, 20.f) }));
        RUNNER_CHECK(rounded < 10000.f && rounded > 9600.f && Rounded(corners, 0.f) == corners);
    }

    /// Corners rounded until they meet leave no edge without a direction, which would fold triangles over.
    void Meeting()
    {
        const Contour step = { { 0.f, 0.f }, { 10.f, 0.f }, { 10.f, 12.f }, { 0.f, 12.f }, { 0.f, 8.4f }, { 3.3f, 8.4f }, { 3.3f, 9.4f }, { 6.7f, 9.4f }, { 6.7f, 7.2f }, { 0.f, 7.2f } };
        std::vector<Path::Vertex> vertices;
        Path(std::vector<Contour>{ Rounded(step, 1.3f) }).Tessellate({ 20.f, 0.f, 0.f, 20.f, 0.f, 0.f }, vertices);
        float turned = 0.f, area = 0.f;
        for (std::size_t i = 0; i + 2 < vertices.size(); i += 3)
        {
            const Point a = vertices[i].Position, b = vertices[i + 1].Position, c = vertices[i + 2].Position;
            const float doubled = (b.X - a.X) * (c.Y - a.Y) - (b.Y - a.Y) * (c.X - a.X);
            turned += doubled;
            area += std::abs(doubled);
        }
        RUNNER_CHECK(area > 0.f && Near(std::abs(turned), area, 1e-4f));
    }

    /// A stroke a pixel wide still covers its own area, and nothing reaches farther than the fade.
    void Thin()
    {
        const Path slanted(Stroke(std::vector<Point>{ { 0, 0 }, { 30, 40 } }, 2.f));
        std::vector<Path::Vertex> vertices;
        slanted.Tessellate({}, vertices);
        RUNNER_CHECK(Near(Covered(slanted), 100.f, 0.05f));
        RUNNER_CHECK(std::ranges::all_of(vertices, [](const Path::Vertex& vertex)
        {
            return vertex.Position.X > -3.f && vertex.Position.X < 33.f && vertex.Position.Y > -3.f && vertex.Position.Y < 43.f;
        }));
    }

    /// A feather keeps the figure's extent, fades in towards its middle and grows with the figure.
    void Feathered()
    {
        const Contour square = { { 0, 0 }, { 100, 0 }, { 100, 100 }, { 0, 100 } };
        const Path soft(std::vector<Contour>{ square }, 20.f);
        // Full inside 60 by 60, and falling from there to nothing half a pixel outside the edge.
        const auto expected = [](float side, float inset)
        {
            const float outer = side + 1.f, inner = side - 2.f * inset;
            return (outer * outer + outer * inner + inner * inner) / 3.f;
        };
        RUNNER_CHECK(Near(Covered(soft), expected(100.f, 20.f)));
        RUNNER_CHECK(Near(Covered(soft, { 3.f, 0.f, 0.f, 3.f, 0.f, 0.f }), expected(300.f, 60.f)));
        // Too small to show it, the edge is as smooth as any.
        const Affine tiny = { 0.01f, 0.f, 0.f, 0.01f, 0.f, 0.f };
        RUNNER_CHECK(Near(Covered(soft, tiny), Covered(Path(std::vector<Contour>{ square }), tiny)));
    }

    const Suite Filled(BRUNNER_TEST_NAME, "areas", Areas);       ///< Triangulation of single outlines.
    const Suite Open(BRUNNER_TEST_NAME, "holes", Holes);         ///< Outlines inside outlines.
    const Suite Drawn(BRUNNER_TEST_NAME, "lines", Lines);        ///< Strokes and rounded corners.
    const Suite Met(BRUNNER_TEST_NAME, "meeting", Meeting);      ///< Rounded corners without an edge between them.
    const Suite Narrow(BRUNNER_TEST_NAME, "thin", Thin);         ///< Figures near the width of the fade.
    const Suite Soft(BRUNNER_TEST_NAME, "feathered", Feathered); ///< Edges that fade over a distance of their own.
}
