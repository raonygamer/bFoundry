#include "Check.hpp"

#include <foundry/display/CameraFilter.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe texture dependencies, colour masks and distinct uniforms at playback.
        struct FilterRecorder final : render::NullRenderer
        {
            using NullRenderer::NullRenderer;

            struct Pass
            {
                render::PassInfo Target;
                render::TargetHandle Source;
                render::BlendState Blend;
                std::array<float, 8> Parameters;
            };

            std::vector<Pass> Passes;
            unsigned Created = 0;
            unsigned Retired = 0;

            void CreateTarget(render::TargetHandle, const render::TargetDescription&) override
            {
                ++Created;
            }

            void DestroyTarget(render::TargetHandle) override
            {
                ++Retired;
            }

            void Draw(const render::PassInfo& pass, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                Pass draw = { pass, call.Textures[0].Target, call.Pipeline.Blend, {} };
                if (call.VertexUniforms.Bytes.size() == sizeof(draw.Parameters) && call.Count == 3 &&
                    call.Textures[0].Sampler.U == render::AddressMode::ClampToEdge && !call.State.DepthWrite && !call.State.DepthTest)
                {
                    std::memcpy(draw.Parameters.data(), call.VertexUniforms.Bytes.data(), sizeof(draw.Parameters));
                    Passes.push_back(draw);
                }
            }
        };

        const TestCase CameraPasses("Camera blur preserves the scene and only resizes the reduced target when needed", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<FilterRecorder>(render::Format::RGBA16);
                const auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                renderer.SetDisplayAspect(16.f / 9.f);
                {
                    render::FrameSurface surface(renderer);
                    display::CameraFilter blur(renderer);
                    std::array projection = { -0.72f, 0.42f, 0.993f, 0.993f };
                    RUNNER_CHECK(!blur.Record(surface, projection, 1.f));
                    blur.SetShaders({ 1 }, { 2 }, { 3 });
                    RUNNER_CHECK(!blur.Record(surface, projection, display::CameraFilter::Threshold));
                    RUNNER_CHECK(!blur.Record(surface, projection, 1.f, { 0.6f, 0.4f }));
                    RUNNER_CHECK(!blur.Record(surface, { 0, 0, 0, 1 }, 1.f));
                    RUNNER_CHECK(!renderer.GetCurrentPass());
                    for (unsigned i = 0; i < 4; ++i)
                    {
                        surface.SetHeight(i >= 2 ? 480 : 210);
                        surface.SetDeepColor(i == 3);
                        const auto size = surface.Begin();
                        const auto pass = *renderer.GetCurrentPass();
                        RUNNER_CHECK(blur.Record(surface, projection, i ? 1.f : 0.5f, { 0.1f, 0.9f }));
                        RUNNER_CHECK(renderer.GetCurrentPass()->Color == pass.Color && renderer.GetCurrentPass()->Depth == pass.Depth);
                        RUNNER_CHECK(surface.Begin() == size);
                        surface.Present();
                    }
                }
                renderer.Finish();
                RUNNER_CHECK(log.Passes.size() == 8 && log.Created == 8 && log.Retired == log.Created);
                RUNNER_CHECK(log.Passes.at(4).Target.ColorFormat == render::Format::BGRA8);
                RUNNER_CHECK(log.Passes.at(6).Target.ColorFormat == render::Format::RGBA16 && log.Passes.at(7).Target.ColorFormat == render::Format::RGBA16);
                const auto& first = log.Passes.at(0);
                const auto& second = log.Passes.at(1);
                RUNNER_CHECK(first.Target.Size.Width == 186 && first.Target.Size.Height == 105 && !first.Target.Depth);
                RUNNER_CHECK(first.Source == second.Target.Color && first.Target.Color == second.Source && first.Source != second.Source);
                RUNNER_CHECK(second.Target.Depth && second.Blend.Enable && second.Blend.WriteMask == 7);
                RUNNER_CHECK(first.Parameters[7] == 1 && second.Parameters[7] == 0);
                RUNNER_CHECK(first.Parameters[0] == -0.72f && first.Parameters[4] == 0.1f && first.Parameters[5] == 0.9f);
                RUNNER_CHECK(second.Parameters[6] == 127.f / 255 && !log.Passes.at(3).Blend.Enable);
                RUNNER_CHECK(first.Target.Color == log.Passes.at(2).Target.Color && first.Target.Color != log.Passes.at(4).Target.Color);
            }
        });
    }
}
