#include "Check.hpp"

#include <foundry/display/SceneGlow.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe target lifetime and filtering on the playback thread.
        struct GlowRecorder final : render::NullRenderer
        {
            using NullRenderer::NullRenderer;
            std::size_t Created = 0;                   ///< Includes the main colour and depth.
            std::size_t Retired = 0;                   ///< All targets retired after the surface leaves scope.
            std::size_t Reflections = 0;               ///< Reduced cameras clearing their own depth.
            std::size_t ColorClears = 0;               ///< Emission clears preserving borrowed scene depth.
            bool Feedback = false;                     ///< Detected a read of the current output.
            std::vector<float> Horizontal;             ///< Horizontal footprints in raster pixels per title pixel.
            std::vector<float> Vertical;               ///< Vertical footprints in raster pixels per title pixel.
            std::vector<render::Extent> SharpPasses;   ///< Full-resolution filter axes.
            std::vector<bool> Accumulated;             ///< History blend enable for each picture.
            std::vector<bool> Halos;                   ///< Eighth-resolution input to the vertical pass.
            std::vector<render::TargetHandle> History; ///< Output of each temporal pass.
            std::vector<render::TargetHandle> Depths;  ///< Depth samples used by the reduced views.
            render::TargetHandle ScreenSource;         ///< Last input to the full-scene blend.
            std::vector<float> Weights;                ///< Full-scene blur weights.

            void CreateTarget(render::TargetHandle, const render::TargetDescription&) override
            {
                ++Created;
            }

            void DestroyTarget(render::TargetHandle) override
            {
                ++Retired;
            }

            void Clear(const render::PassInfo& pass, const render::ClearValues& values) override
            {
                if (!pass.BackBuffer && pass.Depth && values.Color && values.Depth && values.Stencil)
                    ++Reflections;
                if (!pass.BackBuffer && pass.Depth && values.Color && !values.Depth && !values.Stencil)
                    ++ColorClears;
            }

            void Draw(const render::PassInfo& pass, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                if (call.Count != 3 || call.FragmentUniforms.Bytes.size() != 16 || call.State.Viewport.Width != pass.Size.Width || call.State.Viewport.Height != pass.Size.Height)
                    return;
                for (const auto& slot : call.Textures)
                    if (slot.Target && (slot.Target == pass.Color || slot.Target == pass.Depth))
                        Feedback = true;
                std::array<float, 4> values;
                std::memcpy(values.data(), call.FragmentUniforms.Bytes.data(), sizeof(values));
                const auto& blend = call.Pipeline.Blend;
                if (call.State.DepthWrite && call.State.DepthTest && call.State.DepthCompare == render::CompareOperation::Always && call.Textures[0].Sampler.Minify == render::Filter::Nearest)
                    Depths.push_back(call.Textures[0].Target);
                if (call.Pipeline.FragmentShader == render::ShaderHandle{ 3 })
                {
                    if (values[0] != 0.f)
                        Horizontal.push_back(values[0]);
                    if (values[1] != 0.f)
                        Vertical.push_back(values[1]);
                }
                if (call.Pipeline.FragmentShader == render::ShaderHandle{ 5 })
                    SharpPasses.push_back(pass.Size);
                if (values[1] > 0.f && values[2] == 0.6f && blend.SourceColor == render::BlendFactor::SourceAlpha && blend.DestinationColor == render::BlendFactor::InverseSourceAlpha)
                {
                    History.push_back(pass.Color);
                    Accumulated.push_back(blend.Enable);
                    Halos.push_back(call.Textures[1].Target && values[3] == 1.f);
                }
                if (pass.BackBuffer && blend.Enable && blend.DestinationColor == render::BlendFactor::InverseSourceAlpha)
                {
                    ScreenSource = call.Textures[0].Target;
                    Weights.push_back(values[2]);
                }
            }
        };

        const TestCase ReflectionOnly("Reflection filters remain available without a screen shader", []
        {
            auto device = std::make_unique<GlowRecorder>(render::Format::RGBA16);
            const auto& log = *device;
            render::Renderer renderer(std::move(device), true);
            {
                render::FrameSurface surface(renderer);
                display::SceneGlow glow(renderer);
                surface.SetFilterVertex({ 1 });
                glow.SetShaders({ 2 }, {});
                RUNNER_CHECK(!glow.Begin(surface).Width);
                RUNNER_CHECK(glow.BeginReflection(surface).Width);
                const auto color = renderer.GetCurrentPass()->Color;
                RUNNER_CHECK(glow.ResolveReflection(surface) == color);
                surface.Present();
            }
            renderer.Finish();
            RUNNER_CHECK(!log.Feedback && log.Reflections == 1 && log.Retired == log.Created);
        });

        const TestCase SceneGap("A scene gap retires temporal storage without dropping installed programs", []
        {
            auto device = std::make_unique<GlowRecorder>(render::Format::RGBA16);
            const auto& log = *device;
            render::Renderer renderer(std::move(device), true);
            {
                render::FrameSurface surface(renderer);
                surface.SetFilterVertex({ 1 });
                surface.SetDepthShader({ 2 });
                display::SceneGlow glow(renderer);
                glow.SetShaders({ 3 }, { 4 });
                for (unsigned i = 0; i < 2; ++i)
                {
                    const auto size = surface.Begin();
                    RUNNER_CHECK(glow.Begin(surface).Width);
                    RUNNER_CHECK(glow.Resolve(surface, false) == size);
                    glow.Composite(surface, 0.f);
                    surface.Present();
                    glow.Reset();
                }
            }
            renderer.Finish();
            RUNNER_CHECK(log.Created == log.Retired && log.History.size() == 2);
            RUNNER_CHECK(log.History.at(0) != log.History.at(1));
            RUNNER_CHECK(log.Accumulated == std::vector<bool>({ false, false }));
        });

        /// Switching raster sizes replaces history. The mirror and screen filter keep their own scale.
        const TestCase GlowStyle("Only sharp glow filters at scene resolution", []
        {
            auto device = std::make_unique<GlowRecorder>(render::Format::RGBA16);
            const auto& log = *device;
            render::Renderer renderer(std::move(device), true);
            renderer.SetDisplayAspect(16.f / 9.f);
            constexpr render::Extent Full = { 1920, 1080 };
            constexpr render::Extent Quarter = { 480, 270 };
            {
                render::FrameSurface surface(renderer);
                surface.SetHeight(1080);
                surface.SetFilterVertex({ 1 });
                surface.SetDepthShader({ 2 });
                display::SceneGlow glow(renderer);
                glow.SetShaders({ 3 }, { 4 }, { 5 });
                for (unsigned i = 0; i < 4; ++i)
                {
                    const bool sharp = i == 1 || i == 2;
                    if (i)
                        glow.SetStyle(sharp ? display::GlowStyle::Sharp : display::GlowStyle::Original);
                    RUNNER_CHECK(surface.Begin() == Full);
                    const auto depth = renderer.GetCurrentPass()->Depth;
                    if (i == 2)
                    {
                        RUNNER_CHECK(glow.BeginReflection(surface) == Quarter);
                        RUNNER_CHECK(renderer.GetCurrentPass()->Depth != depth);
                        RUNNER_CHECK(glow.ResolveReflection(surface));
                    }
                    RUNNER_CHECK(glow.Begin(surface) == (sharp ? Full : Quarter));
                    RUNNER_CHECK((renderer.GetCurrentPass()->Depth == depth) == sharp);
                    if (i < 2)
                        RUNNER_CHECK(glow.BeginHalo().Width == 240);
                    RUNNER_CHECK(glow.Resolve(surface, false) == Full);
                    glow.Composite(surface, i == 1 ? 0.5f : 0.f);
                    surface.Present();
                }
            }
            renderer.Finish();
            RUNNER_CHECK(!log.Feedback && log.Created == log.Retired);
            RUNNER_CHECK(log.ColorClears == 2 && log.Reflections == 1);
            RUNNER_CHECK(log.SharpPasses == std::vector<render::Extent>(4, Full));
            // Original glow and halo, sharp halo, screen blur, mirror, original glow.
            RUNNER_CHECK(log.Horizontal == std::vector<float>({ 3, 3, 1, 1, 1, 3 }));
            RUNNER_CHECK(log.Vertical == std::vector<float>({ 2.25f, 2.25f, 1, 1, 1, 2.25f }));
            RUNNER_CHECK(log.Weights == std::vector<float>({ 0.5f }));
            RUNNER_CHECK(log.Depths.size() == 4);
            RUNNER_CHECK(log.Halos == std::vector<bool>({ true, true, false, false }));
            RUNNER_CHECK(log.Accumulated == std::vector<bool>({ false, false, true, false }));
            RUNNER_CHECK(log.History.size() == 4 && log.History.at(1) == log.History.at(2));
            RUNNER_CHECK(log.History.at(0) != log.History.at(1) && log.History.at(2) != log.History.at(3));
        });

        const TestCase SharpFirst("Sharp glow supports screen blur without a preceding quarter-resolution view", []
        {
            auto device = std::make_unique<GlowRecorder>(render::Format::RGBA16);
            const auto& log = *device;
            render::Renderer renderer(std::move(device), false);
            {
                render::FrameSurface surface(renderer);
                surface.SetFilterVertex({ 1 });
                surface.SetDepthShader({ 2 });
                display::SceneGlow glow(renderer);
                glow.SetStyle(display::GlowStyle::Sharp);
                glow.SetShaders({ 3 }, { 4 }, { 5 });
                const auto size = surface.Begin();
                RUNNER_CHECK(glow.Begin(surface) == size);
                RUNNER_CHECK(glow.Resolve(surface, false) == size);
                glow.Composite(surface, 0.5f);
                surface.Present();
                glow.SetShaders({ 6 }, { 7 });
                RUNNER_CHECK(glow.Begin(surface).Width == size.Width / 4);
                RUNNER_CHECK(glow.Resolve(surface, false) == size);
                glow.Composite(surface, 0.f);
                surface.Present();
            }
            renderer.Finish();
            RUNNER_CHECK(log.SharpPasses.size() == 2 && log.Depths.size() == 1);
            RUNNER_CHECK(log.Weights == std::vector<float>({ 0.5f }));
            RUNNER_CHECK(log.Accumulated == std::vector<bool>({ false, false }));
            RUNNER_CHECK(!log.Feedback && log.Created == log.Retired);
        });

        /// A change in draw order starts new history even if the same allocation is retained.
        const TestCase Glow("Glow reuses the reduced attachments and resets history on camera cuts and resize", []
        {
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<GlowRecorder>(render::Format::RGBA16);
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                render::TargetHandle recycled;
                {
                    render::FrameSurface surface(renderer);
                    display::SceneGlow glow(renderer);
                    surface.SetFilterVertex({ 1 });
                    RUNNER_CHECK(!glow.Begin(surface).Width);
                    surface.SetDepthShader({ 2 });
                    glow.SetShaders({ 3 }, { 4 }, { 5 });
                    for (unsigned i = 0; i < 5; ++i)
                    {
                        surface.SetDeepColor(i == 4);
                        if (i == 3)
                            surface.SetHeight(210);
                        const auto size = surface.Begin();
                        const auto main = *renderer.GetCurrentPass();
                        // The mirror precedes the normal effect pass and borrows the same attachments.
                        const auto reflected = glow.BeginReflection(surface);
                        const auto mirror = *renderer.GetCurrentPass();
                        RUNNER_CHECK(mirror.Depth && mirror.Depth != main.Depth && mirror.Color != main.Color);
                        RUNNER_CHECK(!glow.BeginHalo().Width);
                        RUNNER_CHECK(glow.ResolveReflection(surface) == mirror.Color);
                        RUNNER_CHECK(renderer.GetCurrentPass()->Color == main.Color && renderer.GetCurrentPass()->Depth == main.Depth);
                        RUNNER_CHECK(!glow.ResolveReflection(surface));
                        const auto quarter = glow.Begin(surface);
                        RUNNER_CHECK(quarter == reflected && renderer.GetCurrentPass()->Color == mirror.Color && renderer.GetCurrentPass()->Depth == mirror.Depth);
                        RUNNER_CHECK(!glow.ResolveReflection(surface));
                        RUNNER_CHECK(renderer.GetCurrentPass()->ColorFormat == (i == 4 ? render::Format::RGBA16 : render::Format::BGRA8));
                        RUNNER_CHECK(quarter.Width == size.Width / 4 && quarter.Height == size.Height / 4);
                        RUNNER_CHECK(renderer.GetCurrentPass()->Depth != main.Depth);
                        if (i == 1)
                        {
                            const auto halo = glow.BeginHalo();
                            RUNNER_CHECK(halo.Width == size.Width / 8 && halo.Height == size.Height / 8);
                        }
                        RUNNER_CHECK(glow.Resolve(surface, i == 2) == size);
                        const auto index = renderer.GetCurrentPass()->Index;
                        if (i == 2)
                            recycled = mirror.Color;
                        glow.Composite(surface, i == 2 ? 0.75f : 0.f);
                        if (i != 2)
                            RUNNER_CHECK(renderer.GetCurrentPass()->Index == index);
                        RUNNER_CHECK(renderer.GetCurrentPass()->Color == main.Color && renderer.GetCurrentPass()->Depth == main.Depth);
                        RUNNER_CHECK(!glow.BeginHalo().Width);
                        surface.Present();
                    }
                }
                renderer.Finish();
                RUNNER_CHECK(log.Reflections == 5 && log.SharpPasses.empty() && !log.ColorClears);
                RUNNER_CHECK(!log.Feedback && log.Created == 20 && log.Retired == log.Created);
                RUNNER_CHECK(log.Accumulated == std::vector<bool>({ false, true, false, false, false }));
                RUNNER_CHECK(log.Halos == std::vector<bool>({ false, true, false, false, false }));
                RUNNER_CHECK(log.History.at(0) == log.History.at(2) && log.History.at(2) != log.History.at(3));
                RUNNER_CHECK(log.Depths.size() == 6 && log.Depths.at(0) == log.Depths.at(3) && log.Depths.at(3) != log.Depths.at(4));
                RUNNER_CHECK(log.History.at(3) != log.History.at(4) && log.Depths.at(4) == log.Depths.at(5));
                RUNNER_CHECK(log.ScreenSource == recycled);
                RUNNER_CHECK(log.Weights == std::vector<float>({ 0.75f }));
            }
        });
    }
}
