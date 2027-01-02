#include "Check.hpp"

#include <foundry/display/TracerBatch.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Inspect procedural beam ranges and copied endpoints after playback.
        struct TracerRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096, .Buffers = true }; ///< Persistent indices.
            std::vector<render::IndexedDraw> Ranges;                                    ///< All planes submitted.
            std::vector<float> Origins;                                                 ///< First segment X coordinate by draw.
            unsigned Uploads = 0;                                                       ///< Transfers of the two immutable quads.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                if (bytes.size() == 24)
                    ++Uploads;
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                if (!call.State.DepthTest || call.State.DepthWrite || !call.Pipeline.Blend.Enable || call.Pipeline.Blend.DestinationColor != render::BlendFactor::One ||
                    call.VertexUniforms.Bytes.size() < 96 || !call.Textures[0].Texture)
                    return;
                Ranges.insert(Ranges.end(), indexed.Ranges.begin(), indexed.Ranges.end());
                std::memcpy(&Origins.emplace_back(), call.VertexUniforms.Bytes.data() + 64, sizeof(float));
            }
        };

        /// The second sprite expires a tick earlier. Sight requests are per picture.
        const TestCase Tracers("Projectile timers and one-frame lasers use ordered instanced planes", []
        {
            using List = black::Tracers;
            static_assert(List::Segment(0x1100) == 17 && List::Segment(0x1260) == 18 && List::Segment(0x12E0) == 19);
            static_assert(List::Segment(0x13F0) == 20 && List::Segment(0x22F0) == 35 && List::Segment(0x23F0) == List::SegmentCount);
            static_assert(List::Segment(4) == List::SegmentCount && List::Segment(0x1200) == List::SegmentCount);
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            const GPointer<black::DrawTexture> image(Base);
            image->Header.Common = d3d::layout::Texture::TypeTexture;
            image->Header.Format = 0x02220C20;
            image->Header.Data = 256;
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<TracerRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                display::TracerBatch batch(renderer);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                List list{};
                batch.Reset(list);
                list.Textures.fill(image);
                renderer.BeginPass({ 1 }, { 2 }, { 64, 64 }, false);
                const auto record = [&]
                {
                    return batch.Record(images, list, { 1, { 64, 64 } }, call);
                };
                RUNNER_CHECK(record() == 0);
                list.Lifetime[0] = list.Lifetime[17] = 1;
                list.Kind[0] = 0;
                list.Kind[17] = 1;
                batch.Set(0, { 1 }, {}, 0, true);
                batch.Set(17, { 2 }, {}, 1, true);
                batch.Set(18, { 3 }, {}, 2, false);
                batch.Set(19, { 4 }, {}, 2, true);
                batch.Set(20, { 5 }, {}, 2, true);
                list.Active = list.Extended = 1;
                list.Vertices = 8;
                RUNNER_CHECK(record() == 5);
                batch.Consume(list);
                batch.Advance(list);
                RUNNER_CHECK(list.Lifetime[0] == 0 && list.Lifetime[17] == 0 && record() == 1);
                batch.Advance(list);
                RUNNER_CHECK(list.Lifetime[0] == List::Free && list.Lifetime[17] == List::Free && record() == 0);
                list.Active = 1;
                list.Vertices = 8;
                batch.Consume(list);
                RUNNER_CHECK(record() == 0);
                batch.Reset(list);
                list.Active = 1;
                RUNNER_CHECK(record() == 0);
                renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Uploads == 1 && log.Ranges.size() == 5);
                RUNNER_CHECK(log.Ranges.at(2).Count == 6 && log.Ranges.at(2).FirstIndex == 6);
                RUNNER_CHECK(log.Ranges.at(3).Count == 12 && log.Ranges.at(3).FirstInstance == 1 && log.Ranges.at(3).InstanceCount == 2);
                RUNNER_CHECK(log.Origins == std::vector<float>({ 1, 2, 3, 1 }));
            }
        });
    }
}
