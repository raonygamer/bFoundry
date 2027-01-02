#include "Check.hpp"

#include <foundry/black/Display.hpp>
#include <foundry/display/FrameSetup.hpp>
#include <foundry/display/TintFilter.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <memory>
#include <semaphore>
#include <thread>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe commands at playback without any native graphics device.
        struct SurfaceRecorder final : render::NullRenderer
        {
            using NullRenderer::NullRenderer;
            std::vector<std::array<float, 8>> Tints;        ///< Filter uniforms at playback.
            std::vector<render::TargetHandle> Sources;      ///< Scene source for each filter.
            std::vector<render::DisplayCurve> Curves;       ///< Transform captured by each output draw.
            std::vector<render::TargetHandle> ScaledDepths; ///< Late depth transfers preserving foreground colour.
            bool FormatMismatch = false;                    ///< Pipeline and attachment must agree.
            unsigned Created = 0;                           ///< Attachments created.
            unsigned Retired = 0;                           ///< Attachments released.
            unsigned Clears = 0;                            ///< Complete clears of both attachments.
            unsigned Uploads = 0;                           ///< Accepted image uploads.
            std::vector<render::TextureHandle> Images;      ///< Image bound to the first sampling slot.
            std::vector<render::DrawState> Draws;           ///< Native triangle batches.
            std::vector<render::PresentInfo> Frames;        ///< One record per swap.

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
            void Draw(const render::PassInfo& pass, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                if (pass.ColorFormat != call.Pipeline.ColorFormat || bool(pass.Depth) != (call.Pipeline.DepthFormat != render::Format::Unknown))
                    FormatMismatch = true;
                if (call.State.DepthWrite && call.Pipeline.Blend.WriteMask == 0 && call.Textures[0].Sampler.Minify == render::Filter::Nearest)
                    ScaledDepths.push_back(call.Textures[0].Target);
                if (call.FragmentUniforms.Bytes.size() == 8 * sizeof(float) && call.Count == 3 && !call.State.DepthWrite && !call.State.DepthTest)
                {
                    std::memcpy(Tints.emplace_back().data(), call.FragmentUniforms.Bytes.data(), 8 * sizeof(float));
                    Sources.push_back(call.Textures[0].Target);
                }
                if (call.FragmentUniforms.Bytes.size() == 16 * sizeof(float))
                {
                    render::DisplayCurve curve;
                    std::memcpy(&curve, call.FragmentUniforms.Bytes.data() + 12 * sizeof(float), sizeof(curve));
                    Curves.push_back(curve);
                }
                Images.push_back(call.Textures[0].Texture);
                Draws.push_back(call.State);
            }

            /// @param frame Final target and visibility.
            void Present(const render::PresentInfo& frame) override
            {
                Frames.push_back(frame);
            }
        };

        /// Hold an actual playback call until the title has tried to submit another frame.
        struct SlowOutput final : render::NullRenderer
        {
            std::binary_semaphore Entered{ 0 };
            std::binary_semaphore Release{ 0 };
            unsigned Presents = 0;
            unsigned Clears = 0;
            unsigned Uploads = 0;
            std::byte Last{};
            bool TimedOut = false;

            void UpdateTexture(render::TextureHandle, std::uint32_t, std::uint32_t, std::span<const std::byte> texels, std::uint32_t) override
            {
                ++Uploads;
                Last = texels[4];
            }

            std::thread::id Worker;

            void Present(const render::PresentInfo&) override
            {
                if (Presents++ == 0)
                {
                    Worker = std::this_thread::get_id();
                    Entered.release();
                    TimedOut = !Release.try_acquire_for(std::chrono::seconds(3));
                }
            }

            void Clear(const render::PassInfo&, const render::ClearValues&) override
            {
                ++Clears;
            }
        };

        const TestCase FrameAdmission("A stalled worker bounds native recording and resumes on a whole picture", []
        {
            auto backend = std::make_unique<SlowOutput>();
            auto* output = backend.get();
            render::Renderer renderer(std::move(backend), true);
            render::FrameSurface surface(renderer);
            surface.Present();
            RUNNER_CHECK(output->Entered.try_acquire_for(std::chrono::seconds(2)));
            RUNNER_CHECK(output->Worker != std::this_thread::get_id());
            surface.Present();
            const auto before = std::chrono::steady_clock::now();
            const auto dropped = surface.Begin();
            surface.SetFilterVertex({ 1 });
            RUNNER_CHECK(!surface.ApplyFilter({ 2 }));
            const auto elapsed = std::chrono::steady_clock::now() - before;
            const bool refused = !renderer.TryBeginFrame(std::chrono::nanoseconds::zero());
            const auto image = surface.CreateImage({ 1, 2 });
            std::byte pixels[16] = {};
            for (unsigned i = 1; i < 100; ++i)
            {
                pixels[8] = static_cast<std::byte>(i);
                surface.UpdateImage(image, pixels, 8);
            }
            pixels[8] = std::byte{};
            output->Release.release();
            renderer.Finish();
            RUNNER_CHECK(!output->TimedOut && refused);
            RUNNER_CHECK(elapsed < std::chrono::seconds(1));
            RUNNER_CHECK(dropped.Width == 0 && surface.Begin().Width == 0 && surface.BeginInterface().Width == 0);
            surface.Present();
            RUNNER_CHECK(surface.GetSkippedFrames() == 1 && renderer.GetFrameIndex() == 2);
            RUNNER_CHECK(surface.Begin().Width != 0);
            surface.SetImageShaders({ 1 }, { 2 });
            const render::NativeVertex vertices[3] = {};
            surface.DrawImage(image, vertices, { 0, 0, 640, 480 }, render::NativeDepth::Overlay);
            surface.Present();
            renderer.Finish();
            RUNNER_CHECK(output->Clears == 3 && output->Presents == 3);
            RUNNER_CHECK(output->Uploads == 1 && output->Last == static_cast<std::byte>(99));
            RUNNER_CHECK(surface.GetSubmittedFrames() == 4);
        });

        /// A filter exchanges the scene colour, preserving depth, contents and the original view size.
        const TestCase Filter("Screen filters chain without feedback and retire both colours on resize", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SurfaceRecorder>();
                const auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                {
                    render::FrameSurface surface(renderer);
                    RUNNER_CHECK(!surface.ApplyFilter({ 2 }));
                    surface.SetFilterVertex({ 1 });
                    const auto size = surface.Begin();
                    const auto initial = *renderer.GetCurrentPass();
                    black::ScreenTint tint{};
                    display::TintFilter::Update(tint, { 1.f, 1.f, 1.f });
                    RUNNER_CHECK(display::TintFilter::Record(surface, { 2 }, tint));
                    RUNNER_CHECK(renderer.GetCurrentPass()->Color == initial.Color);
                    display::TintFilter::Update(tint, { 1.f, 1.f, 210.f / 255.f });
                    tint.Layers[1].Color = { 0, 0, 1, 0.4f };
                    tint.Layers[1].Additive = 1;
                    RUNNER_CHECK(display::TintFilter::Record(surface, { 2 }, tint));
                    const auto filtered = *renderer.GetCurrentPass();
                    RUNNER_CHECK(filtered.Color != initial.Color && filtered.Depth == initial.Depth && surface.Begin() == size);
                    render::TextureBinding input;
                    input.Target = initial.Color;
                    RUNNER_CHECK(!surface.ApplyFilter({ 2 }, {}, std::span(&input, 1)));
                    tint.Override = { 0.f, 1.f, 0.f, 1.f };
                    display::TintFilter::Update(tint, { 1.f, 0.f, 0.f });
                    RUNNER_CHECK(tint.Layers[0].Color == tint.Override);
                    RUNNER_CHECK(display::TintFilter::Record(surface, { 2 }, tint));
                    RUNNER_CHECK(renderer.GetCurrentPass()->Color == initial.Color && renderer.GetCurrentPass()->Depth == initial.Depth);
                    surface.Present();
                    surface.SetHeight(240);
                    RUNNER_CHECK(surface.Begin().Height == 240);
                    RUNNER_CHECK(surface.ApplyFilter({ 2 }));
                    surface.Present();
                }
                renderer.Finish();
                RUNNER_CHECK(log.Tints.size() == 2 && log.Sources.at(0) != log.Sources.at(1));
                RUNNER_CHECK(log.Frames.at(0).Source == log.Sources.at(0));
                const float opacity = 45.f / 255.f;
                RUNNER_CHECK(log.Tints.at(0) == (std::array{ opacity, opacity, 0.f, 1.f - opacity, 0.f, 0.f, 0.4f, 1.f }));
                RUNNER_CHECK(log.Tints.at(1)[0] == 0 && log.Tints.at(1)[1] == 1 && log.Tints.at(1)[3] == 0);
                RUNNER_CHECK(log.Created == 6 && log.Retired == 6 && log.Clears == 2 && !log.Uploads);
            }
        });

        /// Colour grading and the accessibility matrix share one pass per presented frame.
        const TestCase DisplayResponse("Display grading snapshots title inputs, runs once and elides identity", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SurfaceRecorder>();
                const auto* log = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                renderer.SetColourFilter(renderer.ReserveShader(), renderer.ReserveShader());
                render::FrameSurface surface(renderer);
                black::Display display = {};
                display.GammaGains = { 255.f, 127.5f, 0.f };
                display.Brightness = 1.f;
                display.Fade = 0.5f;
                const auto first = foundry::display::SceneCurve(display);
                const render::DisplayCurve expected = { { 2.2f, 1.1f, 0.f }, 1.2f };
                RUNNER_CHECK(first == expected);
                surface.SetCurve(first);
                surface.Present();
                display.Fade = 0;
                const auto black = foundry::display::SceneCurve(display);
                surface.SetCurve(black);
                surface.Present();
                surface.SetCurve({});
                surface.Present();
                renderer.Finish();
                RUNNER_CHECK(log->Curves.size() == 2);
                RUNNER_CHECK(log->Curves[0] == first && log->Curves[1] == black);
                RUNNER_CHECK(log->Frames.size() == 3 && log->Frames[0].Curve == first && log->Frames[1].Curve == black);
                RUNNER_CHECK(log->Frames[2].Curve == render::DisplayCurve{});
                RUNNER_CHECK(log->Uploads == 0);
                renderer.SetColourMatrix(std::array<float, 9>{ 0, 0, 1, 0, 1, 0, 1, 0, 0 });
                surface.SetCurve(first);
                surface.Present();
                renderer.Finish();
                RUNNER_CHECK(log->Curves.size() == 3 && log->Draws.size() == 3);
            }
        });

        /// Simulate a mod taking over only the second scene transfer.
        struct Upscaler final : render::PassObserver
        {
            std::vector<render::SceneInfo> Scenes; ///< Published sources.
            std::vector<render::PassInfo> Targets; ///< Offered transfers.

            void BeforeInterface(render::Backend&, const render::SceneInfo& scene) override
            {
                Scenes.push_back(scene);
            }

            bool ResolveScene(render::Backend&, const render::SceneInfo&, const render::PassInfo& pass) override
            {
                Targets.push_back(pass);
                return Targets.size() == 2;
            }
        };

        /// Capture shader selection and clears on a device with optional scene velocity.
        struct MotionRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096 }; ///< Expose velocity only when requested by the test.
            std::vector<render::ShaderHandle> Vertices;                ///< Selected vertex variants.
            std::vector<render::ShaderHandle> Fragments;               ///< Selected fragment variants.
            std::vector<render::TargetHandle> Cleared;                 ///< Each admitted motion picture starts with empty history.
            std::vector<render::TargetHandle> Retired;                 ///< Target lifetime in playback order.

            /// @return Configured capabilities.
            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            /// @param pass Bound velocity image, if any.
            /// @param values Reset aspects of this picture.
            void Clear(const render::PassInfo& pass, const render::ClearValues& values) override
            {
                if (values.Velocity)
                    Cleared.push_back(pass.Velocity);
            }

            /// @param target Image retired by the surface.
            void DestroyTarget(render::TargetHandle target) override
            {
                Retired.push_back(target);
            }

            /// @param call Shader variants selected when the draw was recorded.
            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                Vertices.push_back(call.Pipeline.VertexShader);
                Fragments.push_back(call.Pipeline.FragmentShader);
            }
        };

        /// Demand is shared by observers and sampled once per admitted picture.
        const TestCase Velocity("Motion follows the scene through filters and stops before the foreground", []
        {
            for (bool threaded : { false, true })
            {
                for (bool supported : { false, true })
                {
                    auto backend = std::make_unique<MotionRecorder>();
                    backend->Features.Velocity = supported;
                    auto* log = backend.get();
                    Upscaler first;
                    Upscaler second;
                    render::Renderer renderer(std::move(backend), threaded);
                    render::FrameSurface surface(renderer);
                    surface.SetHeight(300);
                    surface.SetFilterVertex({ 5 });
                    render::DrawCall call;
                    call.Pipeline.VertexShader = { 1 };
                    call.Pipeline.FragmentShader = { 2 };
                    call.Velocity = { { 3 }, { 4 } };
                    call.Count = 3;
                    const auto size = surface.Begin();
                    renderer.AddObserver(first, render::SceneOutput::Velocity);
                    renderer.AddObserver(first, render::SceneOutput::Velocity);
                    RUNNER_CHECK(!renderer.GetCurrentPass()->Velocity);
                    renderer.Draw(call);
                    surface.Present();
                    renderer.AddObserver(second, render::SceneOutput::Velocity);
                    RUNNER_CHECK(renderer.NeedsVelocity() == supported);
                    RUNNER_CHECK(surface.Begin() == size);
                    const auto image = renderer.GetCurrentPass()->Velocity;
                    RUNNER_CHECK(bool(image) == supported);
                    renderer.Draw(call);
                    RUNNER_CHECK(surface.ApplyFilter({ 6 }));
                    RUNNER_CHECK(renderer.GetCurrentPass()->Velocity == image);
                    RUNNER_CHECK(surface.BeginInterface() == size);
                    RUNNER_CHECK(!renderer.GetCurrentPass()->Velocity);
                    renderer.Draw(call);
                    surface.Present();
                    renderer.RemoveObserver(first);
                    RUNNER_CHECK(renderer.NeedsVelocity() == supported);
                    RUNNER_CHECK(first.Scenes.size() == (supported ? 1u : 0u));
                    surface.RepeatFrame();
                    surface.Present();
                    RUNNER_CHECK(surface.GetPictureIndex() == 2);
                    RUNNER_CHECK(surface.Begin() == size && renderer.GetCurrentPass()->Velocity == image);
                    surface.Present();
                    surface.SetHeight(600);
                    RUNNER_CHECK(surface.Begin().Height == 600);
                    const auto resized = renderer.GetCurrentPass()->Velocity;
                    RUNNER_CHECK((resized != image) == supported);
                    surface.Present();
                    renderer.RemoveObserver(second);
                    RUNNER_CHECK(!renderer.NeedsVelocity());
                    RUNNER_CHECK(surface.Begin().Height == 600 && !renderer.GetCurrentPass()->Velocity);
                    surface.Present();
                    renderer.Finish();
                    RUNNER_CHECK(log->Vertices.at(0).Value == 1 && log->Fragments.at(0).Value == 2);
                    RUNNER_CHECK(log->Vertices.at(1).Value == (supported ? 3u : 1u));
                    RUNNER_CHECK(log->Fragments.at(1).Value == (supported ? 4u : 2u));
                    RUNNER_CHECK(log->Vertices.at(3).Value == 1 && log->Fragments.at(3).Value == 2);
                    RUNNER_CHECK(second.Scenes.size() == (supported ? 3u : 0u));
                    RUNNER_CHECK(log->Cleared.size() == second.Scenes.size());
                    for (std::size_t i = 0; i < second.Scenes.size(); ++i)
                    {
                        const auto& source = second.Scenes[i];
                        RUNNER_CHECK(source.Depth && source.Velocity == (i == 2 ? resized : image));
                        RUNNER_CHECK(log->Cleared.at(i) == source.Velocity);
                        RUNNER_CHECK(std::ranges::count(log->Retired, source.Velocity) == 1);
                    }
                }
            }
        });

        const TestCase Foreground("Scaled scenes resolve once before HUD draws and transfer depth only when requested", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SurfaceRecorder>();
                const auto& log = *backend;
                Upscaler upscaler;
                render::Renderer renderer(std::move(backend), threaded);
                renderer.AddObserver(upscaler);
                renderer.SetDisplayAspect(16.f / 9.f);
                constexpr render::Extent Scene = { 373, 210 };
                constexpr render::Extent Output = { 800, 450 };
                constexpr render::Extent Smaller = { 640, 360 };
                render::TargetHandle sceneDepth;
                {
                    render::FrameSurface surface(renderer);
                    surface.SetHeight(Scene.Height);
                    surface.SetOutputSize({ 800, 600 });
                    surface.SetImageShaders({ 1 }, { 2 });
                    surface.SetFilterVertex({ 3 });
                    surface.SetDepthShader({ 4 });
                    const render::NativeVertex vertices[3] = {};
                    const auto image = renderer.CreateTexture({ .Size = { 1, 1 } });
                    for (int i = 0; i < 2; ++i)
                    {
                        RUNNER_CHECK(surface.Begin() == Scene);
                        sceneDepth = renderer.GetCurrentPass()->Depth;
                        if (i == 1)
                            surface.SetOutputSize(Smaller);
                        surface.DrawTexture(image, vertices, { 0, 0, 320, 240 });
                        RUNNER_CHECK(!renderer.GetCurrentPass()->Depth);
                        renderer.EndPass();
                        RUNNER_CHECK(surface.BeginInterface() == Output);
                        if (!i)
                        {
                            surface.DrawTexture(image, vertices, { 0, 0, 640, 480 }, render::NativeDepth::Test);
                            RUNNER_CHECK(renderer.GetCurrentPass()->Depth && renderer.GetCurrentPass()->Depth != sceneDepth);
                            RUNNER_CHECK(surface.Begin() == Output);
                        }
                        surface.Present();
                    }
                    surface.RepeatFrame();
                    surface.Present();
                    RUNNER_CHECK(surface.BeginInterface() == Smaller);
                    RUNNER_CHECK(surface.ApplyFilter({ 5 }) && !renderer.GetCurrentPass()->Depth);
                    RUNNER_CHECK(surface.Begin() == Smaller && renderer.GetCurrentPass()->Depth);
                    surface.Present();
                    surface.SetHeight(Smaller.Height);
                    RUNNER_CHECK(surface.Begin() == Smaller);
                    const auto color = renderer.GetCurrentPass()->Color;
                    RUNNER_CHECK(surface.BeginInterface() == Smaller && renderer.GetCurrentPass()->Color == color);
                    surface.Present();
                    renderer.DestroyTexture(image);
                }
                renderer.Finish();
                renderer.RemoveObserver(upscaler);
                RUNNER_CHECK(upscaler.Scenes.size() == 2 && upscaler.Targets.size() == 2);
                RUNNER_CHECK(upscaler.Scenes.at(0).Size == Scene && upscaler.Targets.at(0).Size == Output);
                RUNNER_CHECK(upscaler.Scenes.at(0).Source != upscaler.Targets.at(0).Color && !upscaler.Targets.at(0).Depth);
                RUNNER_CHECK(upscaler.Targets.at(0).Color == upscaler.Targets.at(1).Color);
                RUNNER_CHECK(log.Frames.size() == 5 && log.Frames.at(0).Size == Output);
                RUNNER_CHECK(log.Frames.at(1).Source == log.Frames.at(2).Source && !log.Frames.at(2).Shown);
                RUNNER_CHECK(log.Frames.at(3).Size == Smaller && log.Created == log.Retired);
                RUNNER_CHECK(log.ScaledDepths == std::vector{ sceneDepth } && !log.FormatMismatch);
                RUNNER_CHECK(log.Draws.size() == 6 && log.Images.at(1) && log.Images.at(4));
                RUNNER_CHECK(log.Draws.at(4).Scissor.Width == 400 && log.Draws.at(4).Scissor.Height == 225);
            }
        });

        /// Precision changes must leave a repeated picture intact and preserve compatible depth storage.
        const TestCase Precision("Picture precision follows capability and changes only on new frames", []
        {
            using render::Format;
            for (bool threaded : { false, true })
            {
                for (const auto best : { Format::BGRA8, Format::RGBA16 })
                {
                    auto backend = std::make_unique<SurfaceRecorder>(best);
                    const auto& log = *backend;
                    render::Renderer renderer(std::move(backend), threaded);
                    {
                        render::FrameSurface surface(renderer);
                        surface.SetOutputSize({ 800, 600 });
                        surface.SetImageShaders({ 1 }, { 2 });
                        surface.SetFilterVertex({ 3 });
                        surface.SetDepthShader({ 4 });
                        surface.SetDeepColor(true);
                        RUNNER_CHECK(surface.Begin().Width);
                        const auto start = *renderer.GetCurrentPass();
                        RUNNER_CHECK(start.ColorFormat == best);
                        surface.SetDeepColor(false);
                        RUNNER_CHECK(surface.ApplyFilter({ 5 }));
                        RUNNER_CHECK(renderer.GetCurrentPass()->ColorFormat == best);
                        RUNNER_CHECK(surface.BeginInterface().Width == 800);
                        RUNNER_CHECK(surface.Begin().Width == 800);
                        RUNNER_CHECK(surface.GetColorFormat() == best && renderer.GetCurrentPass()->ColorFormat == best);
                        render::DrawCall draw;
                        draw.Count = 3;
                        draw.Pipeline.ColorFormat = Format::BGRA8;
                        draw.Pipeline.DepthFormat = Format::Depth24Stencil8;
                        renderer.Draw(draw);
                        surface.Present();
                        surface.RepeatFrame();
                        surface.Present();
                        RUNNER_CHECK(surface.Begin().Width);
                        RUNNER_CHECK(renderer.GetCurrentPass()->Depth == start.Depth);
                        RUNNER_CHECK(surface.GetColorFormat() == Format::BGRA8);
                        RUNNER_CHECK(surface.ApplyFilter({ 5 }));
                        RUNNER_CHECK(renderer.GetCurrentPass()->ColorFormat == Format::BGRA8);
                        RUNNER_CHECK((renderer.GetCurrentPass()->Color == start.Color) == (best == Format::BGRA8));
                        surface.Present();
                    }
                    renderer.Finish();
                    RUNNER_CHECK(log.Frames.size() == 3 && log.Draws.size() == 5);
                    RUNNER_CHECK(log.Frames.at(0).Source == log.Frames.at(1).Source);
                    RUNNER_CHECK(log.Frames.at(0).SourceFormat == best && log.Frames.at(1).SourceFormat == best);
                    RUNNER_CHECK(log.Frames.at(2).SourceFormat == Format::BGRA8);
                    RUNNER_CHECK(!log.FormatMismatch && log.Created == log.Retired);
                }
            }
        });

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
                    RUNNER_CHECK(surface.GetSubmittedFrames() == 0);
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
                    const auto borrowed = renderer.CreateTexture({ .Size = { 2, 2 } });
                    surface.DrawTexture(borrowed, triangle, { 4, 8, 100, 80 });
                    surface.DrawTexture({}, triangle, { 0, 0, 640, 480 });
                    surface.DrawTexture(borrowed, triangle, { 1, 0, 1, 80 });
                    surface.DrawTexture(borrowed, std::span(triangle).first(2), { 0, 0, 640, 480 });
                    renderer.DestroyTexture(borrowed);
                    surface.DestroyImage(image);
                    surface.DrawImage(image, triangle, { 0, 0, 640, 480 }, render::NativeDepth::Test);
                    surface.Present();
                    surface.Present();
                    RUNNER_CHECK(surface.GetSubmittedFrames() == 4);
                }
                renderer.Finish();
                RUNNER_CHECK(log->Frames.size() == 4 && log->Clears == 3);
                RUNNER_CHECK(log->Frames.at(0).Shown && !log->Frames.at(1).Shown);
                RUNNER_CHECK(log->Frames.at(0).Source == log->Frames.at(1).Source);
                RUNNER_CHECK(log->Frames.at(1).Source != log->Frames.at(2).Source);
                RUNNER_CHECK(log->Frames.at(2).Source == log->Frames.at(3).Source);
                RUNNER_CHECK(log->Created == 4 && log->Retired == 4);
                RUNNER_CHECK(log->Uploads == 1 && log->Draws.size() == 3);
                RUNNER_CHECK(log->Images[0] == log->Images[1] && log->Images[2] && log->Images[2] != log->Images[0]);
                const auto& overlay = log->Draws.at(2);
                RUNNER_CHECK(!overlay.DepthWrite && !overlay.DepthTest);
                RUNNER_CHECK(overlay.Scissor.X == 8 && overlay.Scissor.Y == 12 && overlay.Scissor.Width == 192 && overlay.Scissor.Height == 108);
                const auto& state = log->Draws.at(0);
                RUNNER_CHECK(state.DepthWrite && state.DepthTest);
                RUNNER_CHECK(state.Scissor.X == 20 && state.Scissor.Y == 30 && state.Scissor.Width == 1260 && state.Scissor.Height == 690);
                RUNNER_CHECK(!log->Draws.at(1).DepthWrite && !log->Draws.at(1).DepthTest);
            }
        });
    }
}
