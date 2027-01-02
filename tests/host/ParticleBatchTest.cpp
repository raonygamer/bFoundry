#include "Check.hpp"

#include <foundry/display/ParticleBatch.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe the actual pages on the playback side.
        struct ParticleRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096, .Buffers = true }; ///< Indexed draw support.
            std::vector<std::size_t> Uploads;                                           ///< Persistent index bytes.
            std::vector<unsigned> Counts;                                               ///< Valid instances per page.
            std::vector<float> Modes;                                                   ///< Corner selection per material.
            std::vector<float> First;                                                   ///< First origin on each page.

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
                const auto bytes = call.VertexUniforms.Bytes;
                if (indexed.Ranges.size() != 1 || !call.State.DepthTest || !call.Textures[0].Texture || !call.Pipeline.Blend.Enable || call.State.Cull != render::CullMode::None)
                    return;
                const auto& range = indexed.Ranges.front();
                if (range.Count != 6 || !range.InstanceCount || bytes.size() != 288 + range.InstanceCount * 48 || bytes.size() > 16384)
                    return;
                float mode;
                float first;
                std::memcpy(&mode, bytes.data() + 236, sizeof(mode));
                std::memcpy(&first, bytes.data() + 288, sizeof(first));
                const auto& blend = call.Pipeline.Blend;
                if (call.State.DepthWrite != (mode == 7) || (blend.ColorOperation == render::BlendOperation::ReverseSubtract) != (mode == 5) ||
                    (blend.DestinationColor == render::BlendFactor::InverseSourceAlpha) != (mode == 2))
                    return;
                Counts.push_back(range.InstanceCount);
                Modes.push_back(mode);
                First.push_back(first);
            }
        };

        /// The secondary list has its own lifetime. Splitting a page preserves order across linked blocks.
        const TestCase Particles("Particle pages snapshot live seeds and retire only the selected view", []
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
            const GPointer<black::ParticleStyle> styles(Base + 512);
            const GPointer<black::ParticleGroup> groups(Base + 1536);
            const GPointer<black::ParticleBlock> blocks(Base + 2048);
            const GPointer<black::ParticleSeed> seeds(Base + 4096);
            black::ParticleView camera{};
            camera.Scale = { 1, 2 };
            camera.Far = 100;
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<ParticleRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                display::ParticleBatch batch(renderer);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                black::ParticleQueues queues{};
                for (unsigned i = 0; i < 3; ++i)
                {
                    styles[i].Texture = image;
                    styles[i].Lifetime = 2.f;
                    styles[i].Mode = std::array{ 2U, 5U, 7U }[i];
                    styles[i].Blend = std::array{ 0U, 2U, 1U }[i];
                    styles[i].Flags = i == 2 ? 1 : 0;
                    groups[i] = { GPointer<black::ParticleStyle>::Of(&styles[i]), GPointer<black::ParticleBlock>::Of(&blocks[i]) };
                    const auto list = i == 0 ? 0 : i + 1;
                    queues.Groups[list][0] = GPointer<black::ParticleGroup>::Of(&groups[i]);
                    queues.Counts[list] = 1;
                }
                for (unsigned i = 0; i < 324; ++i)
                    seeds[i].Origin = { static_cast<float>(i), 0, 0, 1 };
                seeds[0].Origin[3] = 0;
                seeds[1].Origin[3] = 2;
                seeds[2].Origin[3] = 3;
                blocks[0] = { GPointer<black::ParticleBlock>::Of(&blocks[3]), {}, 60, seeds };
                blocks[3] = { nullptr, {}, 264, GPointer<black::ParticleSeed>::Of(&seeds[60]) };
                blocks[1] = { nullptr, {}, 4, seeds };
                blocks[2] = { nullptr, {}, 5, seeds };
                renderer.BeginPass({ 1 }, { 2 }, { 64, 64 }, false);
                const auto record = [&](bool secondary)
                {
                    return batch.Record(images, queues, secondary, 2.f, camera, {}, { 1, { 64, 64 } }, call);
                };
                RUNNER_CHECK(record(false) == 322);
                batch.Consume(queues, false);
                RUNNER_CHECK(queues.Counts == (std::array{ -1, -1, -1, 1 }));
                RUNNER_CHECK(record(false) == 0 && record(true) == 2);
                batch.Consume(queues, true);
                RUNNER_CHECK(queues.Counts[3] == -1 && blocks[0].Count == 60);
                seeds[3].Origin = {};
                renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Uploads == std::vector<std::size_t>({ 12 }));
                RUNNER_CHECK(log.Counts == std::vector<unsigned>({ 320, 1, 1, 2 }));
                RUNNER_CHECK(log.Modes == std::vector<float>({ 2, 2, 5, 7 }));
                RUNNER_CHECK(log.First == std::vector<float>({ 3, 323, 3, 3 }));
            }
        });
    }
}
