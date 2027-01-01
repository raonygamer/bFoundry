#include <foundry/fixes/detail/Separation.hpp>
#include <runner/tests/Suite.hpp>

#include <cmath>

namespace
{
    /// Overlapping capsules and sphere pairs must still give the projection loop one finite axis.
    void Overlap()
    {
        using foundry::fixes::CoincidentAxis;
        black::CollisionAxes first = {};
        black::CollisionAxes second = {};
        first.Centre = second.Centre = { -74.f, -3.5f, 35.f, 0.f };
        constexpr black::Vector4 Horizontal = { 1.f, 0.f, 0.f, 0.f };
        RUNNER_CHECK(CoincidentAxis(first, second) == Horizontal);
        first.Centre[2] += .00001f;
        RUNNER_CHECK(CoincidentAxis(first, second)[2] == 1.f);
        first.Centre = second.Centre;
        first.EdgeCount = 1;
        for (auto edge : { black::Vector4{ 0, 1, 0, 0 }, black::Vector4{ 1, 0, 0, 0 }, black::Vector4{ -.3f, -.8f, .5f, 0 } })
        {
            first.Edges[0] = edge;
            const auto normal = CoincidentAxis(first, second);
            RUNNER_CHECK(normal == CoincidentAxis(second, first));
            RUNNER_CHECK(normal[3] == 0 && std::abs(std::hypot(normal[0], normal[1], normal[2]) - 1.f) < 1.e-6f);
            RUNNER_CHECK(std::abs(normal[0] * edge[0] + normal[1] * edge[1] + normal[2] * edge[2]) < 1.e-6f);
            second = first;
            RUNNER_CHECK(CoincidentAxis(first, second) == normal);
            second.EdgeCount = 0;
        }
    }

    const runner::tests::Suite Degenerate(BRUNNER_TEST_NAME, "coincident-shapes", Overlap); ///< No native separating axis.
}
