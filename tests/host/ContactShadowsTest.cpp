#include "Check.hpp"

#include <foundry/display/ContactShadows.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cmath>
#include <cstring>
#include <memory>

namespace foundry::host::tests
{
    namespace
    {
        /// Inspect both receiver types after the title has released its inputs.
        struct ShadowRecorder final : render::NullRenderer
        {
            unsigned Draws = 0;                                ///< Number of combined batches.
            std::array<std::array<float, 6>, 9> Vertices = {}; ///< Triangle and quad in submission order.

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                if (call.Count != Vertices.size() || call.Vertices[0].size() != sizeof(Vertices) || !call.State.DepthTest || call.State.DepthWrite ||
                    call.State.Cull != render::CullMode::None || !call.Pipeline.Blend.Enable || call.Pipeline.Blend.DestinationColor != render::BlendFactor::InverseSourceAlpha ||
                    call.Pipeline.Bindings[0].Stride != sizeof(Vertices[0]) || call.Textures[0].Sampler.U != render::AddressMode::ClampToEdge)
                    return;
                std::memcpy(Vertices.data(), call.Vertices[0].data(), sizeof(Vertices));
                ++Draws;
            }
        };

        /// A tilted plane and floor share one draw, walls and missing textures contribute nothing.
        const TestCase Shadows("Contact shadows batch receivers and keep projection stable across depth bias", []
        {
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<ShadowRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                display::ContactShadows shadows;
                black::Shadow shadow = {};
                shadow.Position = { 3, 2, 1 };
                shadow.Opacity = 0.5f;
                black::ShadowReceiver face = {};
                face.Normal = { 1, 0, 0 };
                shadows.Add(shadow, face);
                shadows.Add(shadow);
                face.Normal = { 0.6f, 0.8f, 0 };
                face.Corners[0] = { 3.25f, 2, 1 };
                shadows.Add(shadow, face);
                shadow.Normal = { 0, 0.8f, 0.6f };
                shadows.Add(shadow);
                shadow.Opacity = 0;
                shadows.Add(shadow);
                shadows.Add(shadow, face);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                const graphics::View view = { 1, { 64, 32 } };
                renderer.BeginPass({ 1 }, { 2 }, view.Size, false);
                RUNNER_CHECK(shadows.Record(renderer, view, call) == 0);
                call.Textures[0].Texture = { 1 };
                RUNNER_CHECK(shadows.Record(renderer, view, call) == 3);
                shadows.Clear();
                RUNNER_CHECK(shadows.Record(renderer, view, call) == 0);
                renderer.Present({ 1 }, view.Size, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Draws == 1);
                const auto& v = log.Vertices;
                RUNNER_CHECK(std::abs(v[0][0] - v[0][3] - 0.25f) < 0.00001f);
                RUNNER_CHECK(std::abs(v[0][1] - 2.02032f) < 0.00001f && v[0][5] == 0.5f);
                RUNNER_CHECK(v[3][0] == 2.5f && v[3][2] == 0.5f && v[8][0] == 3.5f && v[8][2] == 1.5f);
                RUNNER_CHECK(std::abs(v[3][1] - 2.385f) < 0.00001f && std::abs(v[8][1] - 1.635f) < 0.00001f);
            }
        });
    }
}
