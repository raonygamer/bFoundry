#include "Check.hpp"

#include <foundry/display/SkyDome.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>

namespace foundry::host::tests
{
    namespace
    {
        /// Inspect the recorded sky draws without needing a display.
        struct SkyRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .Buffers = true }; ///< Persistent indices.
            std::array<std::uint16_t, 42> Indices = {};          ///< One sector of the dome.
            unsigned Uploads = 0;                                ///< Transfers across both projections.
            unsigned Draws = 0;                                  ///< Valid instanced draws.
            std::array<std::uint32_t, 2> Modes = {};             ///< Recorded projection selectors.
            std::array<float, 2> Gains = {};                     ///< Captured gradient tint.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                if (bytes.size() == sizeof(Indices))
                {
                    ++Uploads;
                    std::memcpy(Indices.data(), bytes.data(), bytes.size());
                }
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                if (Draws >= Modes.size() || indexed.Ranges.size() != 1 || call.VertexUniforms.Bytes.size() != 64 || call.FragmentUniforms.Bytes.size() != 32)
                    return;
                const auto& section = indexed.Ranges.front();
                if (section.Count != 42 || section.InstanceCount != 32 || call.State.DepthWrite || call.Pipeline.BindingCount || call.Textures[1].Sampler.V != render::AddressMode::ClampToEdge)
                    return;
                const auto* data = call.FragmentUniforms.Bytes.data();
                std::memcpy(&Modes[Draws], data + 12, sizeof(std::uint32_t));
                std::memcpy(&Gains[Draws], data, sizeof(float));
                ++Draws;
            }
        };

        /// Modes share one index upload and keep independent colour settings during threaded recording.
        const TestCase Sky("Sky uses one resident sector for both projections and skips missing images", []
        {
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<SkyRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                display::SkyDome sky(renderer);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                call.State.DepthWrite = true;
                const graphics::View view = { 1, { 64, 32 } };
                renderer.BeginPass({ 1 }, {}, view.Size, false);
                RUNNER_CHECK(!sky.Record(view, call));
                call.Textures[0].Texture = { 1 };
                sky.Prepare({ 0.5f, 1.f, 1.f });
                sky.Select({ 1.f, 1.f, 1.f }, false);
                RUNNER_CHECK(sky.Record(view, call));
                call.Textures[1].Texture = { 2 };
                sky.Prepare({ 0.25f, 1.f, 1.f });
                sky.Select({ 1.f, 1.f, 1.f }, true);
                RUNNER_CHECK(sky.Record(view, call));
                renderer.Present({ 1 }, view.Size, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Uploads == 1 && log.Draws == 2);
                RUNNER_CHECK(log.Indices.front() == 0 && log.Indices[1] == 8 && log.Indices.back() == 15);
                RUNNER_CHECK(log.Modes[0] == 0 && log.Modes[1] == 1);
                RUNNER_CHECK(log.Gains[0] == 0.5f && log.Gains[1] == 0.25f);
            }
        });
    }
}
