#include "Check.hpp"

#include <foundry/display/InterfaceBatch.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/host/d3d/SurfaceShape.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Snapshot UI primitives on the playback side, including the direct-stream fallback.
        struct InterfaceRecorder final : render::NullRenderer
        {
            struct Run
            {
                render::TargetHandle Depth;
                render::BlendState Blend;
                render::DrawState State;
                render::Topology Type;
                std::uint32_t Count;
                std::uint32_t Colour;
                float Layer;
                std::array<float, 2> UVScale;
            };

            render::Capabilities Features = render::NullRenderer::GetCapabilities();
            unsigned Uploads = 0;
            unsigned Releases = 0;
            bool Valid = true;
            std::vector<Run> Runs;

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> data) override
            {
                ++Uploads;
                Valid &= data.size() == black::Batch2D::Capacity / 4 * 6 * sizeof(std::uint16_t);
                constexpr std::array<std::uint16_t, 12> Expected = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
                Valid &= !std::memcmp(data.data(), Expected.data(), sizeof(Expected));
            }

            void DestroyBuffer(render::BufferHandle) override
            {
                ++Releases;
            }

            void Draw(const render::PassInfo& pass, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                black::Batch2D::Vertex vertex;
                std::array<float, 6> constants;
                if (call.Vertices[0].size() < sizeof(vertex) || call.VertexUniforms.Bytes.size() != sizeof(constants))
                {
                    Valid = false;
                    return;
                }
                std::memcpy(&vertex, call.Vertices[0].data(), sizeof(vertex));
                std::memcpy(constants.data(), call.VertexUniforms.Bytes.data(), sizeof(constants));
                const auto count = indexed.Ranges.empty() ? call.Count : indexed.Ranges.front().Count;
                if (count > 4)
                    Valid &= Features.Buffers ? indexed.Buffer && indexed.Ranges.size() == 1 : call.Indices.size() == count * sizeof(std::uint16_t);
                Runs.push_back({ pass.Depth, call.Pipeline.Blend, call.State, call.Pipeline.PrimitiveTopology, count, vertex.Colour, constants[2], { constants[4], constants[5] } });
            }
        };

        /// Film surfaces carry pixel coordinates, unlike the normalized coordinates of an atlas.
        const TestCase FilmCoordinates("Canvas UV scale follows visible texels and resets after a pitched image", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            const GPointer<d3d::layout::Texture> header(Base);
            header->Common = d3d::layout::Texture::TypeTexture;
            header->Format = 0x11229;
            header->Data = 256;
            header->Size = d3d::SurfaceShape{ 12, 8, 64 }.Pack();
            auto device = std::make_unique<InterfaceRecorder>();
            auto& log = *device;
            render::Renderer renderer(std::move(device), true);
            render::FrameSurface surface(renderer);
            support::MemoryWatch watch;
            display::MaterialImages images(renderer, watch);
            display::InterfaceBatch ui(renderer, images);
            ui.SetShaders({ 1 }, { 2 });
            black::InterfaceState state = {};
            ui.Begin(state);
            std::array<black::Batch2D::Vertex, 4> vertices = {};
            RUNNER_CHECK(ui.Record(surface, state, 1, Base, vertices));
            header->Format = 0x02211921;
            header->Size = 0;
            RUNNER_CHECK(ui.Record(surface, state, 1, Base, vertices));
            surface.Present();
            renderer.Finish();
            RUNNER_CHECK(log.Valid && log.Runs.size() == 2);
            RUNNER_CHECK((log.Runs.at(0).UVScale == std::array{ 1.f / 12.f, 1.f / 8.f }));
            RUNNER_CHECK((log.Runs.at(1).UVScale == std::array{ 1.f, 1.f }));
        });

        const TestCase Interface("Title UI draws preserve vertex data, clipping, quad reuse and isolated mask depth", []
        {
            for (bool threaded : { false, true })
                for (bool buffers : { false, true })
                {
                    auto device = std::make_unique<InterfaceRecorder>();
                    auto& log = *device;
                    log.Features.Buffers = buffers;
                    render::Renderer renderer(std::move(device), threaded);
                    {
                        render::FrameSurface surface(renderer);
                        support::MemoryWatch watch;
                        display::MaterialImages images(renderer, watch);
                        display::InterfaceBatch ui(renderer, images);
                        ui.SetShaders({ 1 }, { 2 });
                        black::InterfaceState state = {};
                        ui.Begin(state);
                        RUNNER_CHECK(state.Projection[0] == 2.f / 640.f && state.Projection[1] == -2.f / 480.f);
                        std::array<black::Batch2D::Vertex, black::Batch2D::Capacity> vertices = {};
                        auto first = std::span(vertices).first(4);
                        ui.Clip(state, { 680, 0 }, { 750, 70 });
                        RUNNER_CHECK(state.Clip == black::Draw2D::ClipEmpty && !ui.Record(surface, state, 2, 0, first));
                        ui.Clip(state, { 18, 20 }, { 160, 240 });
                        RUNNER_CHECK(!ui.Record(surface, state, 2, 0, first.first(3)));
                        RUNNER_CHECK(!ui.Record(surface, state, 11, 0, first));
                        first[0].Colour = 0xff123456;
                        RUNNER_CHECK(ui.Record(surface, state, 2, 0, vertices));
                        first[0].Colour = 0xff789abc;
                        state.DepthWrite = 1;
                        state.ColourWrite = 0;
                        state.Depth = 4194304.f;
                        RUNNER_CHECK(ui.Record(surface, state, 2, 0, first));
                        state.DepthTest = 1;
                        state.DepthWrite = 0;
                        state.ColourWrite = 1;
                        state.Blend = 2;
                        RUNNER_CHECK(ui.Record(surface, state, 5, 0, first));
                        ui.Begin(state);
                        RUNNER_CHECK(ui.Record(surface, state, 0, 0, first));
                        surface.Present();
                    }
                    renderer.Finish();
                    RUNNER_CHECK(log.Valid && log.Uploads == unsigned(buffers) && log.Releases == log.Uploads);
                    RUNNER_CHECK(log.Runs.size() == 4);
                    const auto& first = log.Runs.at(0);
                    const auto& mask = log.Runs.at(1);
                    const auto& strip = log.Runs.at(2);
                    const auto& lines = log.Runs.at(3);
                    RUNNER_CHECK(first.Count == 384 && first.Colour == 0xff123456 && mask.Count == 6 && mask.Colour == 0xff789abc);
                    RUNNER_CHECK(first.State.Scissor.X == 18 && first.State.Scissor.Y == 20 && first.State.Scissor.Width == 142 && first.State.Scissor.Height == 220);
                    RUNNER_CHECK(mask.Depth != first.Depth && mask.Depth == strip.Depth && lines.Depth == first.Depth);
                    RUNNER_CHECK(mask.Blend.WriteMask == 0 && mask.State.DepthWrite && mask.State.DepthCompare == render::CompareOperation::Always);
                    RUNNER_CHECK(mask.Layer == 4194304.f / 16777215.f);
                    RUNNER_CHECK(strip.State.DepthTest && !strip.State.DepthWrite && strip.Type == render::Topology::TriangleStrip);
                    RUNNER_CHECK(strip.Blend.ColorOperation == render::BlendOperation::ReverseSubtract && strip.Blend.DestinationColor == render::BlendFactor::One);
                    RUNNER_CHECK(lines.Type == render::Topology::Lines && lines.State.Scissor.Width == 640 && !lines.State.DepthTest);
                }
        });
    }
}
