#include "Check.hpp"

#include <foundry/display/GlassBatch.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Inspect glass uniforms after the title overwrites the destruction mask.
        struct GlassRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096, .Buffers = true, .MaxVertexStorageBytes = 65536 }; ///< Vertex table support.
            std::vector<std::size_t> Uploads;                                                                           ///< Index, pane and shard bytes.
            std::vector<render::IndexedDraw> Draws;                                                                     ///< Material and shape order.
            std::vector<unsigned> Masks;                                                                                ///< First destruction byte for each unit.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                Uploads.push_back(bytes.size());
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                if (!call.VertexStorage || !call.State.DepthTest || call.State.DepthWrite || !call.Pipeline.Blend.Enable || call.Pipeline.Blend.DestinationColor != render::BlendFactor::InverseSourceAlpha ||
                    call.VertexUniforms.Bytes.size() < 96 || !call.Textures[0].Texture)
                    return;
                Draws.insert(Draws.end(), indexed.Ranges.begin(), indexed.Ranges.end());
                if (call.VertexUniforms.Bytes.size() == 128)
                    Masks.push_back(std::to_integer<unsigned>(call.VertexUniforms.Bytes[96]));
            }
        };

        /// Breaking a pane only edits the mask. Shards retain material order across page boundaries.
        const TestCase Glass("Glass keeps intact geometry resident and streams shard poses together", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 32768))
            {
                RUNNER_CHECK(false);
                return;
            }
            const GPointer<black::DrawTexture> image(Base);
            image->Header.Common = d3d::layout::Texture::TypeTexture;
            image->Header.Format = 0x02220C20;
            image->Header.Data = 256;
            const GPointer<black::GlassUnit> unit(Base + 512);
            const GPointer<std::uint8_t> mask(Base + 640);
            const GPointer<black::GlassPane> geometry(Base + 4096);
            *unit = { geometry, 129, 1, mask };
            const GPointer<black::GlassPage> pages(Base + 768);
            const GPointer<black::GlassShard> shards(Base + 1536);
            pages[0].Count = 2;
            pages[0].Shards[0] = shards;
            pages[0].Shards[1] = shards + 1;
            pages[0].Next = pages + 1;
            pages[1].Count = 1;
            pages[1].Shards[0] = shards + 2;
            shards[0].Corners = 3;
            shards[1].Corners = 4;
            shards[2].Corners = 3;
            shards[2].Reflective = 1;

            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<GlassRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                display::GlassBatch batch(renderer, watch);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                black::Glass list{};
                list.Materials[0] = { image, { unit }, 1, {} };
                renderer.BeginPass({ 1 }, { 2 }, { 64, 64 }, false);
                const auto record = [&]
                {
                    return batch.Record(images, list, {}, {}, { 1, { 64, 64 } }, call);
                };
                mask[0] = 3;
                mask[16] = 255;
                RUNNER_CHECK(record() == 3);
                mask[0] = 2;
                RUNNER_CHECK(record() == 2);
                geometry[1].Normal[0] += 1;
                list.Textures[0] = image;
                list.Heads[0] = pages;
                RUNNER_CHECK(record() == 5);
                mask[0] = 0;
                mask[16] = 254;
                list.Textures[0] = nullptr;
                RUNNER_CHECK(record() == 0);
                renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Masks == std::vector<unsigned>({ 3, 2, 2 }));
                RUNNER_CHECK(log.Uploads == std::vector<std::size_t>({ 24, 129 * 112, 3 * 176, 129 * 112 }));
                RUNNER_CHECK(log.Draws.size() == 6);
                RUNNER_CHECK(log.Draws.at(2).FirstIndex == 6 && log.Draws.at(2).Count == 6);
                RUNNER_CHECK(log.Draws.at(3).Count == 3 && log.Draws.at(3).FirstInstance == 1);
                RUNNER_CHECK(log.Draws.at(4).InstanceCount == 129 && log.Draws.at(5).FirstInstance == 2);
            }
        });
    }
}
