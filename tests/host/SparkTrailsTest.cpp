#include "Check.hpp"

#include <foundry/display/SparkTrails.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Capture the procedural draws after the recorder has consumed the title pointers.
        struct SparkRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096, .Buffers = true }; ///< Persistent indices.
            unsigned Uploads = 0;                                                       ///< Number of geometry transfers.
            std::vector<render::IndexedDraw> Ranges;                                    ///< All sections in order.
            std::vector<std::size_t> Sizes;                                             ///< Uniform bytes in each draw.
            float Prior = 0;                                                            ///< First element of the previous view matrix.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                if (bytes.size() == 31 * 6 * sizeof(std::uint16_t))
                    ++Uploads;
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                Ranges.insert(Ranges.end(), indexed.Ranges.begin(), indexed.Ranges.end());
                Sizes.push_back(call.VertexUniforms.Bytes.size());
                if (Sizes.back() >= 148)
                    std::memcpy(&Prior, call.VertexUniforms.Bytes.data() + 144, sizeof(Prior));
            }
        };

        /// A change of page resets the instance index and does not change the resident index buffer.
        const TestCase Sparks("Spark trails sample simulation time and batch only live intervals", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 8192))
            {
                RUNNER_CHECK(false);
                return;
            }
            const GPointer<black::DrawTexture> image(Base);
            image->Header.Common = d3d::layout::Texture::TypeTexture;
            image->Header.Format = 0x02220C20;
            image->Header.Data = 256;
            const GPointer<black::SparkDefinition> effect(Base + 512);
            effect->Duration = 0.125f;
            const GPointer<black::SparkGroup> groups(Base + 1024);
            black::SparkEmitter emitter = {};
            emitter.Texture = image;
            emitter.Definition = effect;
            auto& layer = emitter.Layers[0];
            layer.Groups = groups;
            layer.Lifetime = 0.25f;
            layer.LastSpawn = 0.875f;

            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<SparkRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                display::SparkTrails trails(renderer);
                graphics::Projection eye = {};
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                const auto frame = [&]
                {
                    renderer.BeginPass({ 1 }, {}, { 64, 64 }, false);
                    const auto count = trails.Record(images, { 1, { 64, 64 } }, eye, std::span(&emitter, 1), call);
                    renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                    renderer.Finish();
                    return count;
                };
                constexpr float Step = 1.f / 32.f;
                eye[0] = 1.f;
                trails.Sample(eye, 1.f - Step, Step, false, false);
                eye[0] = 2.f;
                trails.Sample(eye, 1.f, Step, false, false);
                layer.Count = 4;
                groups->Birth = { 0.875f, 0.875f, 0.75f, 0.9375f };
                RUNNER_CHECK(frame() == 3 && log.Ranges.size() == 2 && log.Prior == 2.f);
                RUNNER_CHECK(log.Ranges.at(0).InstanceCount == 2 && log.Ranges.at(0).Count == 12);
                RUNNER_CHECK(log.Ranges.at(1).FirstIndex == 6 && log.Ranges.at(1).Count == 18 && log.Ranges.at(1).FirstInstance == 2);
                eye[0] = 3.f;
                trails.Sample(eye, 2.f, Step, true, false);
                layer.Count = 164;
                for (int i = 0; i < 41; ++i)
                    groups[i].Birth.fill(0.875f);
                RUNNER_CHECK(frame() == 164 && log.Prior == 2.f && log.Sizes.size() == 3);
                RUNNER_CHECK(log.Sizes.at(1) == 2624 + 160 * 80 && log.Sizes.at(2) == 2624 + 4 * 80);
                RUNNER_CHECK(log.Ranges.at(2).InstanceCount == 160 && log.Ranges.at(3).FirstInstance == 0 && log.Ranges.at(3).InstanceCount == 4);
                trails.Sample(eye, 1.f, Step, true, true);
                RUNNER_CHECK(frame() == 164 && log.Prior == 3.f);
                trails.Sample(eye, 2.f, Step, false, false);
                RUNNER_CHECK(frame() == 0 && log.Uploads == 1);
            }
        });
    }
}
