#include "Check.hpp"

#include <foundry/graphics/FrameGraph.hpp>

#include <algorithm>

namespace foundry::host::tests
{
    namespace
    {
        const TestCase FrameOrder("A frame respects input lifetimes, dependencies and stable ties", []
        {
            using graphics::FramePass;
            constexpr auto Camera = Identifier("test:camera");
            constexpr auto World = Identifier("test:world");
            constexpr auto Water = Identifier("test:water");
            constexpr auto Light = Identifier("test:light");
            constexpr auto Filter = Identifier("test:filter");
            const std::array inputs = { Camera };
            std::array passes = {
                FramePass{ Filter, { Light, Water }, 7 },
                FramePass{ Water, { World }, 1 },
                FramePass{ Light, { World }, 1 },
                FramePass{ World, { Camera }, 0 }
            };
            graphics::FrameGraph graph;
            RUNNER_CHECK(graph.Compile(passes, inputs));
            const auto valid = [&]
            {
                return std::ranges::equal(graph.GetStage(0), std::array{ World }) &&
                       std::ranges::equal(graph.GetStage(1), std::array{ std::min(Water, Light), std::max(Water, Light) }) &&
                       graph.GetStage(2).empty() && std::ranges::equal(graph.GetStage(7), std::array{ Filter });
            };
            RUNNER_CHECK(valid());
            std::ranges::reverse(passes);
            RUNNER_CHECK(graph.Compile(passes, inputs) && valid());
            RUNNER_CHECK(!graph.Compile(passes) && valid());
            passes.front().After[0] = Light;
            RUNNER_CHECK(!graph.Compile(passes, inputs) && valid());
            passes.front().After[0] = Camera;
            passes[1].After[0] = Water;
            passes[2].After[0] = Light;
            RUNNER_CHECK(!graph.Compile(passes, inputs) && valid());
            passes[1].Name = World;
            RUNNER_CHECK(!graph.Compile(passes, inputs) && valid());
        });
    }
}
