#include "Check.hpp"

#include <foundry/graphics/FilterGraph.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

namespace foundry::host::tests
{
    namespace
    {
        /// Capture physical bindings in actual playback order.
        struct GraphRecorder final : render::NullRenderer
        {
            using NullRenderer::NullRenderer;

            struct DrawRecord
            {
                render::ShaderHandle Shader;
                render::TargetHandle Source;
                render::TargetHandle Output;
            };

            std::vector<DrawRecord> Draws;

            void Draw(const render::PassInfo& pass, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                Draws.push_back({ call.Pipeline.FragmentShader, call.Textures[0].Target, pass.Color });
            }
        };

        const TestCase FilterSchedule("Filter schedules retain the last valid plan and reuse only expired images", []
        {
            constexpr Identifier Scene("test:scene");
            constexpr Identifier First("test:first");
            constexpr Identifier Second("test:second");
            constexpr Identifier Third("test:third");
            constexpr Identifier Finish("test:finish");
            constexpr Identifier Other("test:other");
            const std::array imports = { graphics::FilterInput{ Scene } };
            const std::array passes = {
                graphics::FilterPass{ Finish, { Third }, { 4 } },
                graphics::FilterPass{ Third, { Second }, { 3 }, 2 },
                graphics::FilterPass{ Other, { Scene }, { 5 } },
                graphics::FilterPass{ Second, { First }, { 2 }, 2 },
                graphics::FilterPass{ First, { Scene }, { 1 }, 2 }
            };
            const std::array outputs = { Other, Finish };
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<GraphRecorder>(render::Format::RGBA16);
                auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                renderer.SetDisplayAspect(2.f);
                {
                    render::FrameSurface surface(renderer);
                    graphics::FilterGraph graph(renderer);
                    RUNNER_CHECK(graph.Compile(imports, passes, outputs));
                    auto broken = passes;
                    broken.back().Reads[0] = Finish;
                    RUNNER_CHECK(!graph.Compile(imports, broken, outputs));
                    broken.back().Reads[0] = Identifier("missing:source");
                    RUNNER_CHECK(!graph.Compile(imports, broken, outputs));
                    broken.back() = passes.front();
                    RUNNER_CHECK(!graph.Compile(imports, broken, outputs));
                    broken = passes;
                    broken.back().Divisor = 0;
                    RUNNER_CHECK(!graph.Compile(imports, broken, outputs));
                    const auto size = surface.Begin();
                    const auto scene = *renderer.GetCurrentPass();
                    std::array inputs = { scene.Color };
                    graphics::FilterRun prepared = { .Output = Other, .Vertex = { 10 }, .Size = { size.Width + 1, size.Height }, .Replace = true };
                    RUNNER_CHECK(graph.Prepare(prepared));
                    RUNNER_CHECK(!graph.Submit(surface, inputs));
                    RUNNER_CHECK(!graph.Submit(surface, inputs));
                    prepared.Size = size;
                    RUNNER_CHECK(graph.Prepare(prepared));
                    prepared.Inputs = inputs;
                    RUNNER_CHECK(!graph.Prepare(prepared));
                    RUNNER_CHECK(!graph.Submit(surface, inputs));
                    graphics::FilterRun run = { .Output = Other, .Vertex = { 10 }, .Inputs = inputs };
                    RUNNER_CHECK(!graph.Record(surface, run));
                    run.Output = Finish;
                    inputs[0] = {};
                    RUNNER_CHECK(!graph.Record(surface, run));
                    inputs[0] = scene.Color;
                    RUNNER_CHECK(graph.Record(surface, run));
                    RUNNER_CHECK(renderer.GetCurrentPass()->Color == scene.Color && renderer.GetCurrentPass()->Depth == scene.Depth);
                    run.Output = Other;
                    run.Size = size;
                    run.Destination = renderer.CreateTarget({ size, scene.ColorFormat });
                    run.Inputs = {};
                    RUNNER_CHECK(graph.Prepare(run));
                    RUNNER_CHECK(graph.Submit(surface, inputs));
                    RUNNER_CHECK(!graph.Submit(surface, inputs));
                    surface.Begin();
                    renderer.DestroyTarget(run.Destination);
                    surface.Present();
                }
                renderer.Finish();
                RUNNER_CHECK(log.Draws.size() == 5);
                for (std::size_t i = 0; i < log.Draws.size(); ++i)
                {
                    const auto& draw = log.Draws.at(i);
                    RUNNER_CHECK(draw.Shader.Value == i + 1 && draw.Source && draw.Source != draw.Output);
                    if (i)
                        RUNNER_CHECK(draw.Source == log.Draws.at(i - 1).Output);
                }
                RUNNER_CHECK(log.Draws.at(0).Output == log.Draws.at(2).Output);
                RUNNER_CHECK(log.Draws.at(0).Source == log.Draws.at(3).Output);
            }
        });
    }
}
