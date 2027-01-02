#include <foundry/display/SceneGlow.hpp>

#include <foundry/host/render/NativeDraw.hpp>

#include <algorithm>

namespace foundry::display
{
    using namespace host::render;

    namespace
    {
        /// Quarter-resolution emission or reflected colour.
        constexpr Identifier Light = Identifier("foundry:light");
        /// Eighth-resolution emission.
        constexpr Identifier Halo = Identifier("foundry:halo");
        /// Shared first blur axis.
        constexpr Identifier Horizontal = Identifier("foundry:light_horizontal");
        /// First halo axis.
        constexpr Identifier WideHorizontal = Identifier("foundry:halo_horizontal");
        /// Filtered halo to mix with light.
        constexpr Identifier WideVertical = Identifier("foundry:halo_vertical");
        /// Filter result without temporal accumulation.
        constexpr Identifier Blurred = Identifier("foundry:blurred");
        /// History update without a halo.
        constexpr Identifier Narrow = Identifier("foundry:glow");
        /// History update with a halo.
        constexpr Identifier Wide = Identifier("foundry:glow_halo");

        /// @param values Three-tap direction, opacity and halo flag at USA 0x171C60.
        /// @return Fragment block with static storage.
        graphics::FilterParameters Blur(std::span<const float, 4> values)
        {
            return { .Fragment = { std::as_bytes(values) } };
        }
    }

    SceneGlow::SceneGlow(Renderer& renderer) noexcept :
        recorder(renderer),
        graph(renderer)
    {
    }

    SceneGlow::~SceneGlow()
    {
        Release(glow);
        Release(halo);
        recorder.DestroyTarget(history);
        SetShaders({}, {});
    }

    void SceneGlow::SetShaders(ShaderHandle blur, ShaderHandle scale)
    {
        if (blur)
        {
            const std::array inputs = { graphics::FilterInput{ Light }, graphics::FilterInput{ Halo, 8 } };
            const std::array passes = {
                graphics::FilterPass{ Horizontal, { Light }, blur, 4 },
                graphics::FilterPass{ WideHorizontal, { Halo }, blur, 8 },
                graphics::FilterPass{ WideVertical, { WideHorizontal }, blur, 8 },
                graphics::FilterPass{ Blurred, { Horizontal }, blur, 4 },
                graphics::FilterPass{ Narrow, { Horizontal }, blur, 4 },
                graphics::FilterPass{ Wide, { Horizontal, WideVertical }, blur, 4 }
            };
            if (!graph.Compile(inputs, passes, std::array{ Blurred, Narrow, Wide }))
            {
                recorder.DestroyShader(blur);
                recorder.DestroyShader(scale);
                return;
            }
        }
        recorder.DestroyShader(blurShader);
        recorder.DestroyShader(scaleShader);
        blurShader = blur;
        scaleShader = scale;
    }

    void SceneGlow::Release(Layer& layer)
    {
        recorder.DestroyTarget(layer.Depth);
        recorder.DestroyTarget(layer.Color);
        layer = {};
    }

    void SceneGlow::Draw(TargetHandle source, const std::array<float, 4>& parameters, BlendState blend)
    {
        const auto& pass = *recorder.GetCurrentPass();
        DrawCall call;
        call.Pipeline.VertexShader = vertex;
        call.Pipeline.FragmentShader = scaleShader;
        call.Pipeline.ColorFormat = colorFormat;
        call.Pipeline.DepthFormat = pass.Depth ? Format::Depth24Stencil8 : Format::Unknown;
        call.Pipeline.Blend = blend;
        call.State.Viewport = call.State.Scissor = { 0, 0, pass.Size.Width, pass.Size.Height };
        call.Textures[0].Target = source;
        call.Textures[0].Sampler.U = call.Textures[0].Sampler.V = AddressMode::ClampToEdge;
        call.FragmentUniforms = { std::as_bytes(std::span(parameters)) };
        call.Count = 3;
        recorder.Draw(call);
    }

    Extent SceneGlow::Open(Layer& layer, unsigned divisor)
    {
        if (!layer.Color)
        {
            layer.Size = { std::max(1u, size.Width / divisor), std::max(1u, size.Height / divisor) };
            layer.Color = recorder.CreateTarget({ layer.Size, colorFormat });
            layer.Depth = recorder.CreateTarget({ layer.Size, Format::Depth24Stencil8 });
            if (!layer.Color || !layer.Depth)
            {
                Release(layer);
                return {};
            }
        }
        recorder.BeginPass(layer.Color, layer.Depth, layer.Size, false);
        if (sceneDepth)
            ScaleDepth(recorder, vertex, depthShader, sceneDepth, layer.Size, true);
        else
            recorder.Clear({ .Color = true, .Depth = true, .Stencil = true, .Area = { 0, 0, layer.Size.Width, layer.Size.Height } });
        return layer.Size;
    }

    Extent SceneGlow::Begin(FrameSurface& surface)
    {
        return Start(surface, true);
    }

    Extent SceneGlow::BeginReflection(FrameSurface& surface)
    {
        return Start(surface, false);
    }

    TargetHandle SceneGlow::ResolveReflection(FrameSurface& surface)
    {
        const auto* pass = recorder.GetCurrentPass();
        if (!pass || !glow.Color || pass->Color != glow.Color || sceneDepth)
            return {};
        const bool filtered = Filter(surface, Blurred, glow.Color);
        surface.Begin();
        return filtered ? glow.Color : TargetHandle{};
    }

    Extent SceneGlow::Start(FrameSurface& surface, bool shareDepth)
    {
        vertex = surface.GetFilterVertex();
        depthShader = surface.GetDepthShader();
        if (!vertex || !blurShader || (shareDepth && (!depthShader || !scaleShader)))
            return {};
        const auto requested = surface.Begin();
        if (!requested.Width || !requested.Height)
            return {};
        if (requested != size || colorFormat != surface.GetColorFormat())
        {
            Release(glow);
            Release(halo);
            recorder.DestroyTarget(history);
            history = {};
            fresh = true;
            size = requested;
            colorFormat = surface.GetColorFormat();
        }
        sceneDepth = shareDepth ? recorder.GetCurrentPass()->Depth : TargetHandle{};
        resolved = false;
        wide = false;
        const auto extent = Open(glow, 4);
        if (!extent.Width)
            sceneDepth = {};
        return extent;
    }

    Extent SceneGlow::BeginHalo()
    {
        if (!sceneDepth)
            return {};
        const auto extent = Open(halo, 8);
        wide = extent.Width != 0;
        return extent;
    }

    bool SceneGlow::Filter(FrameSurface& surface, Identifier output, TargetHandle destination, BlendState blend)
    {
        // USA 0x177C13 and 0x177C42 combine halo upsampling and temporal blending on the last axis.
        static constexpr std::array Across = { 1.f, 0.f, 1.f, 0.f };
        static constexpr std::array Down = { 0.f, 1.f, 1.f, 0.f };
        static constexpr std::array Fade = { 0.f, 1.f, 0.6f, 0.f };
        static constexpr std::array Mix = { 0.f, 1.f, 0.6f, 1.f };
        static const std::array Blocks = { Blur(Across), Blur(Across), Blur(Down), Blur(Down), Blur(Fade), Blur(Mix) };
        const std::array inputs = { glow.Color, halo.Color };
        return graph.Record(surface, { output, vertex, inputs, Blocks, destination, size, blend });
    }

    Extent SceneGlow::Resolve(FrameSurface& surface, bool cut)
    {
        if (!sceneDepth)
            return surface.Begin();
        sceneDepth = {};
        if (!history)
            history = recorder.CreateTarget({ glow.Size, colorFormat });
        if (!history)
            return surface.Begin();
        BlendState blend;
        blend.Enable = !fresh && !cut;
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        resolved = Filter(surface, wide ? Wide : Narrow, history, blend);
        fresh = !resolved;
        return surface.Begin();
    }

    void SceneGlow::Composite(FrameSurface& surface, float blurAmount)
    {
        if (!resolved || surface.Begin() != size || surface.GetColorFormat() != colorFormat)
            return;
        BlendState blend;
        blend.Enable = true;
        blend.DestinationColor = BlendFactor::One;
        blend.WriteMask = 7;
        Draw(history, { 1.f / size.Width, 1.f / size.Height, 1.f }, blend);

        if (!(blurAmount > 0.f))
            return;
        // USA 0x1772E0 reuses the first colour target once the glow has been consumed.
        const auto scene = recorder.GetCurrentPass()->Color;
        recorder.BeginPass(glow.Color, {}, glow.Size, false);
        Draw(scene, { 1.f / glow.Size.Width, 1.f / glow.Size.Height, 1.f });
        const bool filtered = Filter(surface, Blurred, glow.Color);
        surface.Begin();
        if (!filtered)
            return;
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        Draw(glow.Color, { 1.f / size.Width, 1.f / size.Height, std::min(1.f, blurAmount) }, blend);
    }
}
