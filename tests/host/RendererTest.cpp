#include "Check.hpp"

#include <foundry/host/render/null/NullRenderer.hpp>

#include <foundry/host/render/RendererFactory.hpp>

#include <foundry/host/nv2a/GPU.hpp>
#include <foundry/host/nv2a/GammaTable.hpp>
#include <foundry/host/render/PassObserver.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Records what reaches playback, including the order of uploads and retirement.
        struct GeometryRecorder final : render::NullRenderer
        {
            render::Capabilities Features{ .Buffers = true }; ///< Advertise geometry storage to the recorder.
            std::vector<render::IndexedDraw> Sections;        ///< Ordered sections received in playback.
            std::string Events;                               ///< Upload, draw and release order.
            render::BufferHandle Indices;                     ///< Storage bound by the indexed draw.
            render::BufferHandle Created;                     ///< Last table allocated during playback.
            render::BufferHandle Bound;                       ///< Last table passed to a draw.
            std::byte Uploaded{};                             ///< First byte of the upload at playback.
            std::byte Uniform{};                              ///< First byte of the shared vertex block.

            /// @return Capabilities including support for persistent geometry.
            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            /// Remember storage allocations independently of vertex and index buffers.
            ///
            /// @param buffer Storage handle at playback.
            /// @param usage Allowed access.
            void CreateBuffer(render::BufferHandle buffer, std::size_t, render::BufferUsage usage) override
            {
                if (usage == render::BufferUsage::VertexStorage)
                    Created = buffer;
            }

            /// @param bytes Snapshot made when recording the upload.
            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                Events += 'U';
                Uploaded = bytes.front();
            }

            /// @param call Shared state or an ordinary transient draw.
            /// @param indexed Ranges sharing the same bindings.
            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                Bound = call.VertexStorage;
                if (!indexed.Buffer)
                {
                    Events += 'T';
                    return;
                }
                Events += 'D';
                Indices = indexed.Buffer;
                Sections.assign(indexed.Ranges.begin(), indexed.Ranges.end());
                if (!call.VertexUniforms.Bytes.empty())
                    Uniform = call.VertexUniforms.Bytes.front();
            }

            /// Record release after the last use of the buffer.
            void DestroyBuffer(render::BufferHandle) override
            {
                Events += 'R';
            }
        };

        /// Storage access is independent of geometry support and bounded by the device range.
        const TestCase VertexStorage("Vertex shader tables honor the device limit and recording order", []
        {
            constexpr auto Usage = render::BufferUsage::VertexStorage;
            for (const bool threaded : { false, true })
            {
                auto backend = std::make_unique<GeometryRecorder>();
                backend->Features.MaxVertexStorageBytes = 64;
                backend->Features.Buffers = false;
                const auto* playback = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                RUNNER_CHECK(!renderer.CreateBuffer(64));
                RUNNER_CHECK(!renderer.CreateBuffer(0, Usage));
                RUNNER_CHECK(!renderer.CreateBuffer(65, Usage));
                const auto table = renderer.CreateBuffer(64, Usage);
                RUNNER_CHECK(table);
                std::byte data[64] = { std::byte{ 11 } };
                renderer.UpdateBuffer(table, 0, data);
                data[0] = {};
                renderer.BeginPass({ 1 }, {}, { 16, 16 }, false);
                render::DrawCall state;
                state.VertexStorage = table;
                state.Count = 3;
                renderer.Draw(state);
                state.VertexStorage = {};
                renderer.EndPass();
                renderer.DestroyBuffer(table);
                renderer.Present({ 1 }, { 16, 16 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(playback->Events == "UTR");
                RUNNER_CHECK(playback->Created == table && playback->Bound == table);
                RUNNER_CHECK(playback->Uploaded == std::byte{ 11 });
            }
            render::Renderer renderer(std::make_unique<GeometryRecorder>(), false);
            RUNNER_CHECK(!renderer.CreateBuffer(1, Usage));
        });

        /// Validate every section in element units, even when the last range wraps a 32-bit sum.
        const TestCase IndexBounds("Indexed batches check the complete range against byte capacity", []
        {
            render::IndexedDraw ranges[] = { { 3 }, { 3, 1, 3 } };
            const render::IndexedBatch batch{ { 1 }, ranges };
            RUNNER_CHECK(batch.Fits(12, false));
            RUNNER_CHECK(!batch.Fits(11, false));
            RUNNER_CHECK(batch.Fits(24, true));
            RUNNER_CHECK(!batch.Fits(23, true));
            ranges[1].FirstIndex = 0xFFFFFFFFu;
            RUNNER_CHECK(!batch.Fits(24, true));
            RUNNER_CHECK(!render::IndexedBatch{}.Fits(24, false));
        });

        /// Both recording modes must keep one immutable snapshot for the entire ordered run.
        const TestCase IndexedPlayback("Indexed sections share state and outlive the caller's spans", []
        {
            for (const bool threaded : { false, true })
            {
                auto backend = std::make_unique<GeometryRecorder>();
                const auto* playback = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                const auto buffer = renderer.CreateBuffer(12);
                RUNNER_CHECK(buffer);
                std::byte bytes[12] = { std::byte{ 7 } };
                renderer.UpdateBuffer(buffer, 0, bytes);
                bytes[0] = std::byte{ 8 };
                render::DrawCall state;
                state.VertexUniforms.Bytes = bytes;
                render::IndexedDraw ranges[] = { { 3, 2, 3, -1, 4 }, { 3, 1, 0, 5, 6 } };
                const render::IndexedBatch batch{ buffer, ranges };
                renderer.Draw(state, batch);
                renderer.BeginPass({ 1 }, {}, { 16, 16 }, false);
                renderer.Draw(state);
                renderer.Draw(state, batch);
                ranges[0] = {};
                bytes[0] = {};
                state.Count = 3;
                renderer.Draw(state, { buffer, {} });
                renderer.Draw(state, { {}, ranges });
                state.Indices = bytes;
                renderer.Draw(state, batch);
                renderer.Draw(state);
                renderer.EndPass();
                renderer.DestroyBuffer(buffer);
                renderer.Present({ 1 }, { 16, 16 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(playback->Events == "UDTR");
                RUNNER_CHECK(playback->Uploaded == std::byte{ 7 });
                RUNNER_CHECK(playback->Uniform == std::byte{ 8 });
                RUNNER_CHECK(playback->Indices == buffer);
                RUNNER_CHECK(playback->Sections.size() == 2);
                const auto& first = playback->Sections.at(0);
                RUNNER_CHECK(first.Count == 3 && first.InstanceCount == 2 && first.FirstIndex == 3);
                RUNNER_CHECK(first.VertexOffset == -1 && first.FirstInstance == 4);
                RUNNER_CHECK(playback->Sections.at(1).FirstInstance == 6);
            }
        });

        /// Desktop colors must survive a clipped game brightness ramp without changing other channels.
        const TestCase NativeDisplayLevels("Native display images recover the nearest reachable channel levels", []
        {
            nv2a::GammaTable ramp = {};
            for (unsigned i = 0; i < nv2a::GammaLevels; ++i)
            {
                ramp[4 * i] = static_cast<std::uint8_t>(std::min(i * 2, 255u));
                ramp[4 * i + 1] = static_cast<std::uint8_t>(255 - i);
                ramp[4 * i + 2] = static_cast<std::uint8_t>(i);
                ramp[4 * i + 3] = 255;
            }
            const auto inverse = nv2a::InverseGamma(ramp);
            for (unsigned i = 0; i < nv2a::GammaLevels; ++i)
            {
                const unsigned blue = ramp[4 * inverse[4 * i]];
                RUNNER_CHECK(blue <= i && i - blue <= 1);
                RUNNER_CHECK(ramp[4 * inverse[4 * i + 1] + 1] == i);
                RUNNER_CHECK(inverse[4 * i + 2] == i && inverse[4 * i + 3] == 255);
            }
            RUNNER_CHECK(inverse[4 * 255] == 128);
            // Clip both ends, flatten another channel, and leave a wide gap in the third.
            for (unsigned i = 0; i < nv2a::GammaLevels; ++i)
            {
                ramp[4 * i] = static_cast<std::uint8_t>(std::clamp(i, 15u, 201u));
                ramp[4 * i + 1] = 28;
                ramp[4 * i + 2] = i < 20 ? 100 : 240;
            }
            const auto altered = nv2a::InverseGamma(ramp);
            for (unsigned i = 0; i < nv2a::GammaLevels; ++i)
            {
                RUNNER_CHECK(ramp[4 * altered[4 * i]] == std::clamp(i, 15u, 201u));
                RUNNER_CHECK(altered[4 * i + 1] == 0);
                RUNNER_CHECK(altered[4 * i + 2] == (i <= 170 ? 0 : 20));
            }
        });

        /// Observer allocations share the recorder's identifier space without allocating storage.
        const TestCase ObserverHandles("Observer handles are distinct from recorded resources", []
        {
            auto backend = std::make_unique<render::NullRenderer>();
            RUNNER_CHECK(backend->GetCapabilities().Backend == render::BackendKind::Null);
            render::Renderer renderer(std::move(backend), false);
            const auto texture = renderer.ReserveTexture();
            const auto shader = renderer.ReserveShader();
            constexpr std::uint32_t Words[] = { 0x07230203u };
            RUNNER_CHECK(texture && texture != renderer.CreateTexture({ .Size = { 1, 1 } }));
            RUNNER_CHECK(shader && shader != renderer.CreateShader(render::ShaderStage::Vertex, Words));
        });

        /// The same shaders at different attachment densities must produce separate pipelines.
        const TestCase RasterSamples("Raster sample counts participate in pipeline lookup", []
        {
            const render::PipelineDescription regular;
            RUNNER_CHECK(regular.Samples == 1);
            auto multi = regular;
            for (std::uint8_t count : { 2, 4, 8 })
            {
                multi.Samples = count;
                RUNNER_CHECK(multi != regular);
                RUNNER_CHECK(render::HashOf(multi) != render::HashOf(regular));
            }
        });

        /// Tracks scene resolution and pass boundaries during playback.
        struct Borders final : render::PassObserver
        {
            std::vector<std::string> Events;
            std::vector<render::PassInfo> Passes;
            std::vector<render::PresentInfo> Pictures;
            bool Replace = false;

            bool ResolveScene(render::Backend&, const render::SceneInfo& scene, const render::PassInfo& target) override
            {
                RUNNER_CHECK(scene.Sample.X == 0.25f && scene.Sample.Y == -0.125f);
                RUNNER_CHECK(scene.Source != target.Color && scene.Frame == target.Frame);
                RUNNER_CHECK(scene.Size.Width == 640 && target.Size.Width == 1280);
                Events.emplace_back("resolve");
                return Replace;
            }

            void MarkedPass(render::Backend&, const render::PassInfo& pass, std::span<const std::byte> data) override
            {
                RUNNER_CHECK(data.size() == 1 && data.front() == std::byte{ 42 });
                Events.push_back("marker " + std::to_string(pass.Index));
            }

            void BeforeInterface(render::Backend&, const render::SceneInfo& scene) override
            {
                Events.push_back("scene " + std::to_string(scene.Frame));
            }

            void FrameBegin(render::Backend&, const render::FrameInfo& frame) override
            {
                Events.push_back("frame " + std::to_string(frame.Index));
            }

            void PassBegin(render::Backend&, const render::PassInfo& pass) override
            {
                Events.push_back("pass " + std::to_string(pass.Index));
                Passes.push_back(pass);
            }

            void PassEnd(render::Backend&, const render::PassInfo& pass) override
            {
                Events.push_back("end " + std::to_string(pass.Index));
            }

            void Present(render::Backend&, const render::PresentInfo& picture) override
            {
                Pictures.push_back(picture);
                Events.push_back("present");
            }

            void FrameEnd(render::Backend&, const render::FrameInfo& frame) override
            {
                Events.push_back("frame end " + std::to_string(frame.Index));
            }
        };

        nv2a::ColorSurface Color(bjit::guest::Address address)
        {
            return { { address, 2560, 640, 480 }, nv2a::ColorFormat::X8R8G8B8Zero };
        }

        /// An observer matching an independent image needs the same display transform as the source.
        const TestCase DisplayTransform("Observers receive only the colour operations applied to each frame", []
        {
            struct Output final : render::PassObserver
            {
                std::uint32_t Count = 0;

                void Present(render::Backend&, const render::PresentInfo& picture) override
                {
                    if (Count == 0)
                    {
                        RUNNER_CHECK(picture.ColourRows && picture.GammaRamp);
                        const auto& rows = *picture.ColourRows;
                        RUNNER_CHECK(rows[2] == 1 && rows[5] == 1 && rows[8] == 1 && rows[3] > 0);
                    }
                    else
                    {
                        RUNNER_CHECK(!picture.ColourRows && !picture.GammaRamp);
                    }
                    ++Count;
                }
            } output;
            render::Renderer renderer(render::CreateNullBackend(render::Format::RGBA16), false);
            renderer.AddObserver(output);
            renderer.SetColourFilter(renderer.ReserveShader(), renderer.ReserveShader());
            renderer.SetColourMatrix(std::array<float, 9>{ 0, 0, 1, 0, 1, 0, 1, 0, 0 });
            constexpr render::Extent Size{ 64, 64 };
            const auto source = renderer.CreateTarget({ .Size = Size, .PixelFormat = render::Format::RGBA16 });
            renderer.Present(source, Size, render::Format::RGBA16, true, renderer.ReserveTexture());
            renderer.SetColourMatrix(std::nullopt);
            renderer.Present(renderer.CreateTarget({ .Size = Size }), Size, render::Format::BGRA8);
            renderer.Finish();
            RUNNER_CHECK(output.Count == 2);
            renderer.RemoveObserver(output);
        });

        /// A live precision switch also replaces the gamma output at unchanged resolution.
        const TestCase ColorDepth("Title colour depth changes between frames within device limits", []
        {
            for (auto limit : { render::Format::RGBA16, render::Format::BGRA8 })
            {
                render::Renderer renderer(render::CreateNullBackend(limit), false);
                Borders observer;
                renderer.AddObserver(observer);
                nv2a::GPU gpu(renderer);
                const std::array<std::uint8_t, nv2a::GPU::GammaEntries> ramp{};
                gpu.SetGammaRamp(ramp, ramp, ramp);
                const auto surface = Color(0x80100000);
                for (bool deep : { false, true, true })
                {
                    gpu.SetDeepColor(deep);
                    gpu.Present(surface);
                }
                renderer.Finish();
                const auto& pictures = observer.Pictures;
                RUNNER_CHECK(pictures.size() == 3);
                RUNNER_CHECK(pictures[0].SourceFormat == limit && pictures[1].SourceFormat == render::Format::BGRA8 && pictures[2].SourceFormat == limit);
                RUNNER_CHECK(pictures[0].GammaRamp && pictures[0].GammaRamp == pictures[1].GammaRamp && pictures[1].GammaRamp == pictures[2].GammaRamp);
                RUNNER_CHECK(pictures[0].Source && pictures[1].Source && pictures[2].Source);
                RUNNER_CHECK((pictures[0].Source != pictures[1].Source) == (limit == render::Format::RGBA16));
                RUNNER_CHECK((pictures[1].Source != pictures[2].Source) == (limit == render::Format::RGBA16));
                renderer.RemoveObserver(observer);
            }
        });

        // Records the same frames on the render thread and on the recording one.
        void CheckPasses(bool threaded)
        {
            render::Renderer renderer(render::CreateNullBackend(), threaded);
            Borders borders;
            renderer.AddObserver(borders);
            nv2a::GPU gpu(renderer);
            const nv2a::ZetaSurface depth{ { 0x80200000, 2560, 640, 480 }, nv2a::ZetaFormat::Z24S8 };
            gpu.SetBackBuffer(0x80100000, { 640, 480 });

            gpu.SetSurfaces(Color(0x80300000), depth);
            gpu.Clear({ .Color = true, .Area = { 0, 0, 640, 480 } });
            gpu.Clear({ .Depth = true, .Area = { 0, 0, 640, 480 } });
            gpu.SetSurfaces(Color(0x80100000), depth);
            gpu.Clear({ .Color = true, .Area = { 0, 0, 640, 480 } });
            gpu.SetInterface(true);
            gpu.Clear({ .Color = true, .Area = { 0, 0, 10, 10 } });
            gpu.Clear({ .Color = true, .Area = { 0, 0, 10, 10 } });
            gpu.SetInterface(false);
            std::byte value{ 42 };
            const auto* current = renderer.GetCurrentPass();
            RUNNER_CHECK(current && current->Color && current->Depth);
            gpu.MarkPass(borders, { &value, 1 });
            RUNNER_CHECK(!renderer.GetCurrentPass());
            // Nothing has drawn since, so a second marker refers to the same pass.
            renderer.MarkPass(borders, { &value, 1 });
            gpu.Present(Color(0x80100000));
            // The next frame has no pass to mark yet.
            renderer.MarkPass(borders, { &value, 1 });
            // Rebinding the same surfaces does not split the next frame's pass.
            gpu.SetSurfaces(Color(0x80100000), depth);
            gpu.Clear({ .Color = true, .Area = { 0, 0, 640, 480 } });
            gpu.SetSurfaces(Color(0x80100000), depth);
            gpu.Clear({ .Color = true, .Area = { 0, 0, 640, 480 } });
            gpu.Present(Color(0x80100000));

            renderer.Finish();
            RUNNER_CHECK(renderer.GetFrameIndex() == 2);
            RUNNER_CHECK(renderer.GetBackend().GetFrameIndex() == 2);

            const std::vector<std::string> expected = {
                "frame 0",
                "pass 0",
                "end 0",
                "pass 1",
                "end 1",
                "scene 0",
                "pass 2",
                "end 2",
                "marker 2",
                "marker 2",
                "present",
                "frame end 0",
                "frame 1",
                "pass 0",
                "end 0",
                "present",
                "frame end 1",
            };
            RUNNER_CHECK(borders.Events == expected);
            RUNNER_CHECK(borders.Passes.size() == 4);
            if (borders.Passes.size() == 4)
            {
                RUNNER_CHECK(!borders.Passes[0].BackBuffer);
                RUNNER_CHECK(borders.Passes[1].BackBuffer);
                RUNNER_CHECK(borders.Passes[0].Depth == borders.Passes[1].Depth);
                RUNNER_CHECK(borders.Passes[0].Color != borders.Passes[1].Color);
                RUNNER_CHECK(borders.Passes[1].Color == borders.Passes[2].Color);
            }
            renderer.RemoveObserver(borders);
        }

        const TestCase Direct("Independent frames preserve an unfinished title pass and release producer storage", []
        {
            render::Renderer renderer(render::CreateNullBackend(), true);
            Borders borders;
            renderer.AddObserver(borders);
            render::Renderer synchronous(render::CreateNullBackend(), false);
            synchronous.SetDirectShaders(render::ShaderHandle{ 1 }, render::ShaderHandle{ 2 });
            RUNNER_CHECK(!synchronous.HasDirectOutput() && !renderer.HasDirectOutput());
            renderer.SetDirectShaders(render::ShaderHandle{ 1 }, render::ShaderHandle{ 2 });
            RUNNER_CHECK(renderer.HasDirectOutput());
            const auto target = renderer.CreateTarget({ .Size = { 64, 64 }, .PixelFormat = render::Format::BGRA8 });
            renderer.BeginPass(target, {}, { 64, 64 }, true);
            renderer.Finish();

            auto image = std::make_shared<render::DirectImage>();
            image->Size = { 1, 1 };
            auto frame = std::make_shared<render::DirectFrame>();
            frame->Size = { 128, 128 };
            frame->Image = image;
            frame->Batches.push_back({ { 0, 0, 128, 128 }, 0, 3 });
            RUNNER_CHECK(!renderer.SubmitDirect(frame));
            image->Texels.resize(4);
            RUNNER_CHECK(!renderer.SubmitDirect(frame));
            frame->Vertices.resize(3);
            const std::weak_ptr atlas = image;
            image.reset();
            for (int i = 0; i < 2; ++i)
            {
                RUNNER_CHECK(renderer.SubmitDirect(frame));
                renderer.Finish();
            }
            RUNNER_CHECK(renderer.GetBackend().GetFrameIndex() == 2);
            RUNNER_CHECK(renderer.GetFrameIndex() == 0);
            std::vector<std::string> events = { "frame 0", "pass 0" };
            RUNNER_CHECK(borders.Events == events);
            RUNNER_CHECK(renderer.SubmitDirect(std::move(frame)));
            renderer.ReleaseDirect();
            RUNNER_CHECK(atlas.expired());
            renderer.Present(target, { 64, 64 }, render::Format::BGRA8);
            renderer.Finish();
            events.insert(events.end(), { "end 0", "present", "frame end 0" });
            RUNNER_CHECK(borders.Events == events);
            RUNNER_CHECK(renderer.GetFrameIndex() == 1);
            renderer.RemoveObserver(borders);
        });

        const TestCase Resolve("Only a successful observer resolve replaces the scene stretch", []
        {
            for (bool threaded : { false, true })
            {
                for (bool replace : { false, true })
                {
                    render::Renderer renderer(render::CreateNullBackend(), threaded);
                    Borders observer;
                    observer.Replace = replace;
                    renderer.AddObserver(observer);
                    const render::Extent size{ 640, 480 };
                    const render::Extent output{ 1280, 720 };
                    const auto source = renderer.CreateTarget({ .Size = size, .PixelFormat = render::Format::BGRA8 });
                    const auto target = renderer.CreateTarget({ .Size = output, .PixelFormat = render::Format::BGRA8 });
                    const render::SceneSample sample{ .X = 0.25f, .Y = -0.125f, .Resolve = true };
                    renderer.BeginPass(source, {}, size, true, {}, sample);
                    const auto scene = renderer.BeforeInterface(source, size, sample);
                    RUNNER_CHECK(!renderer.BeforeInterface(source, size).Source);
                    renderer.BeginPass(target, {}, output, false, scene);
                    renderer.Clear({});
                    renderer.EndPass();
                    renderer.BeginPass(target, {}, output, true);
                    renderer.Present(target, output, render::Format::BGRA8);
                    renderer.Finish();
                    std::vector<std::string> events = { "frame 0", "pass 0", "end 0", "scene 0", "resolve" };
                    if (!replace)
                        events.insert(events.end(), { "pass 1", "end 1" });
                    events.insert(events.end(), { "pass 2", "end 2", "present", "frame end 0" });
                    RUNNER_CHECK(observer.Events == events);
                    RUNNER_CHECK(observer.Passes.front().Sample.X == sample.X);
                    RUNNER_CHECK(observer.Passes.front().Sample.Y == sample.Y);
                    RUNNER_CHECK(!observer.Passes.back().Sample.Resolve);
                    renderer.RemoveObserver(observer);
                }
            }
        });

        const TestCase Passes("Clears into the same surfaces form one pass, and observers see its borders", []
        {
            CheckPasses(false);
        });

        const TestCase ThreadedPasses("Frames recorded for the render thread reach the backend and its observers in order", []
        {
            CheckPasses(true);
        });
    }
}
