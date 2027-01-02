#include "Check.hpp"

#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

namespace foundry::host::tests
{
    namespace
    {
        struct BoundRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .Buffers = true };
            unsigned Draws = 0;
            unsigned Visible = 0;

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void Draw(const render::PassInfo&, const render::DrawCall&, const render::IndexedBatch& indexed) override
            {
                ++Draws;
                if (indexed.Camera)
                    for (const auto& sphere : indexed.Bounds)
                        Visible += indexed.Camera->Intersects(sphere);
            }
        };

        const TestCase ClipPlanes("Bounds touching any clip plane remain visible", []
        {
            auto clip = graphics::View{}.Clip;
            clip[12] = -2.f;
            const auto camera = render::Frustum::FromClip(clip);
            RUNNER_CHECK(camera.Intersects({ { 2.f, 0.f, 0.5f }, 0.f }));
            RUNNER_CHECK(camera.Intersects({ { 0.f, 0.f, 0.f }, 1.f }));
            RUNNER_CHECK(!camera.Intersects({ { 0.f, 0.f, 0.f }, 0.99f }));
            RUNNER_CHECK(!camera.Intersects({ { 3.5f, 0.f, 0.f }, 0.1f }));
            RUNNER_CHECK(!camera.Intersects({ { 2.f, -2.f, 0.f }, 0.5f }));
            RUNNER_CHECK(!camera.Intersects({ { 2.f, 2.f, 0.f }, 0.5f }));
            RUNNER_CHECK(!camera.Intersects({ { 2.f, 0.f, -0.5f }, 0.1f }));
            RUNNER_CHECK(!camera.Intersects({ { 2.f, 0.f, 1.5f }, 0.1f }));
            RUNNER_CHECK(camera.Intersects({ { 2.f, 0.f, 1.5f }, -1.f }));
        });

        const TestCase BoundsSnapshot("A batch snapshots the camera and rejects incomplete bounds", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<BoundRecorder>();
                auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                auto camera = render::Frustum::FromClip(graphics::View{}.Clip);
                std::array bounds = { render::DrawBounds{}, render::DrawBounds{ { 3.f, 0.f, 0.f }, 1.f } };
                const std::array draws = { render::IndexedDraw{ 3 }, render::IndexedDraw{ 3, 1, 3 } };
                const render::IndexedBatch batch = { { 1 }, draws, &camera, bounds };
                RUNNER_CHECK(batch.Fits(12, false));
                renderer.BeginPass({ 1 }, {}, { 16, 16 }, false);
                auto broken = batch;
                broken.Bounds = broken.Bounds.first(1);
                RUNNER_CHECK(!broken.Fits(12, false));
                renderer.Draw({}, broken);
                renderer.Draw({}, batch);
                camera = {};
                bounds = {};
                renderer.EndPass();
                renderer.Finish();
                RUNNER_CHECK(log.Draws == 1 && log.Visible == 1);
            }
        });
    }
}
