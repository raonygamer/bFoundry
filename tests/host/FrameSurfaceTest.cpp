#include "Check.hpp"

#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe commands at playback without any native graphics device.
        struct SurfaceRecorder final : render::NullRenderer
        {
            unsigned Created = 0;                    ///< Attachments created.
            unsigned Retired = 0;                    ///< Attachments released.
            unsigned Clears = 0;                     ///< Complete clears of both attachments.
            unsigned Uploads = 0;                    ///< Accepted image uploads.
            std::vector<render::DrawState> Draws;    ///< Native triangle batches.
            std::vector<render::PresentInfo> Frames; ///< One record per swap.

            /// Count allocations independently of pass restarts.
            void CreateTarget(render::TargetHandle, const render::TargetDescription&) override
            {
                ++Created;
            }

            /// Count attachment releases.
            void DestroyTarget(render::TargetHandle) override
            {
                ++Retired;
            }

            /// @param values Aspects reset before drawing.
            void Clear(const render::PassInfo&, const render::ClearValues& values) override
            {
                if (values.Depth && values.Color && values.Stencil)
                    ++Clears;
            }

            /// Count complete texture uploads.
            void UpdateTexture(render::TextureHandle, std::uint32_t, std::uint32_t, std::span<const std::byte>, std::uint32_t) override
            {
                ++Uploads;
            }

            /// @param call Shared native draw state.
            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                Draws.push_back(call.State);
            }

            /// @param frame Final target and visibility.
            void Present(const render::PresentInfo& frame) override
            {
                Frames.push_back(frame);
            }
        };

        /// All producers in a single frame must agree on its size and share the same attachments.
        const TestCase NativeSurface("Native frames keep presentation, overlay and depth state across pass restarts", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SurfaceRecorder>();
                const auto* log = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                {
                    render::FrameSurface surface(renderer);
                    const render::Extent initial = { 640, 480 };
                    RUNNER_CHECK(surface.Begin() == initial);
                    renderer.EndPass();
                    renderer.SetDisplayAspect(16.f / 9.f);
                    surface.SetHeight(720);
                    RUNNER_CHECK(surface.Begin() == initial);
                    surface.Present();
                    surface.RepeatFrame();
                    surface.Present();
                    const render::Extent resized = { 1280, 720 };
                    RUNNER_CHECK(surface.Begin() == resized);
                    surface.SetImageShaders({ 1 }, { 2 });
                    const auto image = surface.CreateImage({ 2, 2 });
                    RUNNER_CHECK(image && !surface.CreateImage({ 1, 0 }));
                    std::byte texels[16] = {};
                    surface.UpdateImage(image, texels, 0);
                    surface.UpdateImage(image, texels, 4);
                    surface.UpdateImage(image, texels, 12);
                    surface.UpdateImage(image, texels, 8);
                    const render::NativeVertex triangle[3] = {};
                    surface.DrawImage(image, triangle, { 10, 20, 650, 500 }, render::NativeDepth::Write);
                    surface.DrawImage(image, triangle, { 0, 0, 0, 0 }, render::NativeDepth::Overlay);
                    surface.DrawImage(image, triangle, { 0, 0, 640, 480 }, render::NativeDepth::Overlay);
                    surface.DestroyImage(image);
                    surface.DrawImage(image, triangle, { 0, 0, 640, 480 }, render::NativeDepth::Test);
                    surface.Present();
                    surface.Present();
                }
                renderer.Finish();
                RUNNER_CHECK(log->Frames.size() == 4 && log->Clears == 3);
                RUNNER_CHECK(log->Frames.at(0).Shown && !log->Frames.at(1).Shown);
                RUNNER_CHECK(log->Frames.at(0).Source == log->Frames.at(1).Source);
                RUNNER_CHECK(log->Frames.at(1).Source != log->Frames.at(2).Source);
                RUNNER_CHECK(log->Frames.at(2).Source == log->Frames.at(3).Source);
                RUNNER_CHECK(log->Created == 4 && log->Retired == 4);
                RUNNER_CHECK(log->Uploads == 1 && log->Draws.size() == 2);
                const auto& state = log->Draws.at(0);
                RUNNER_CHECK(state.DepthWrite && state.DepthTest);
                RUNNER_CHECK(state.Scissor.X == 20 && state.Scissor.Y == 30 && state.Scissor.Width == 1260 && state.Scissor.Height == 690);
                RUNNER_CHECK(!log->Draws.at(1).DepthWrite && !log->Draws.at(1).DepthTest);
            }
        });
    }
}
