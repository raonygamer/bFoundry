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

        const TestCase ResourceOrder("Frame resources order readers and writers without retaining overwritten work", []
        {
            using graphics::FramePass;
            constexpr Identifier History("test:history");
            constexpr Identifier Color("test:color");
            constexpr Identifier Image("test:image");
            constexpr Identifier Begin("test:begin");
            constexpr Identifier Sample("test:sample");
            constexpr Identifier Clear("test:clear");
            constexpr Identifier Mix("test:mix");
            constexpr Identifier Present("test:present");
            const std::array imports = { History };
            std::array passes = {
                FramePass{ Begin, {}, 0, {}, { Color } },
                FramePass{ Sample, {}, 0, { Color }, { Image } },
                FramePass{ Clear, {}, 0, {}, { Color } },
                FramePass{ Mix, {}, 0, { Color, History }, { History } },
                FramePass{ Present, {}, 1, { History }, {} }
            };
            graphics::FrameGraph graph;
            RUNNER_CHECK(graph.Compile(passes, imports));
            RUNNER_CHECK(std::ranges::equal(graph.GetStage(0), std::array{ Begin, Sample, Clear, Mix }));
            RUNNER_CHECK(graph.Compile(passes, imports, std::array{ Present }));
            RUNNER_CHECK(std::ranges::equal(graph.GetStage(0), std::array{ Clear, Mix }));
            RUNNER_CHECK(std::ranges::equal(graph.GetStage(1), std::array{ Present }));
            RUNNER_CHECK(graph.Compile(passes, imports, std::array{ Image }));
            RUNNER_CHECK(std::ranges::equal(graph.GetStage(0), std::array{ Begin, Sample }) && graph.GetStage(1).empty());
            RUNNER_CHECK(!graph.Compile(passes, {}, std::array{ Image }));
            RUNNER_CHECK(!graph.Compile(passes, imports, std::array{ Identifier("test:unknown") }));
            passes[1].After[0] = Clear;
            RUNNER_CHECK(!graph.Compile(passes, imports));
            passes[1].After[0] = {};
            passes[2].Writes[1] = Color;
            RUNNER_CHECK(!graph.Compile(passes, imports));
            passes[2].Writes[1] = {};
            passes[1].Stage = 1;
            RUNNER_CHECK(!graph.Compile(passes, imports));
            RUNNER_CHECK(std::ranges::equal(graph.GetStage(0), std::array{ Begin, Sample }) && graph.GetStage(1).empty());
        });
    }
}
