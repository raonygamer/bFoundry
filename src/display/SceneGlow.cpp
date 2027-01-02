#include <foundry/display/SceneGlow.hpp>

#include <foundry/host/render/NativeDraw.hpp>

#include <algorithm>

namespace foundry::display
{
    using namespace host::render;

    SceneGlow::SceneGlow(Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    SceneGlow::~SceneGlow()
    {
        Release(glow);
        Release(halo);
        recorder.DestroyTarget(history);
        SetShaders({}, {});
    }

    void SceneGlow::SetShaders(ShaderHandle blur, ShaderHandle scale) noexcept
    {
        recorder.DestroyShader(blurShader);
        recorder.DestroyShader(scaleShader);
        blurShader = blur;
        scaleShader = scale;
    }

    void SceneGlow::Release(Layer& layer)
    {
        recorder.DestroyTarget(layer.Temporary);
        recorder.DestroyTarget(layer.Depth);
        recorder.DestroyTarget(layer.Color);
        layer = {};
    }

    void SceneGlow::Draw(ShaderHandle shader, TargetHandle source, const std::array<float, 4>& parameters, BlendState blend, TargetHandle extra)
    {
        const auto& pass = *recorder.GetCurrentPass();
        DrawCall call;
        call.Pipeline.VertexShader = vertex;
        call.Pipeline.FragmentShader = shader;
        call.Pipeline.ColorFormat = colorFormat;
        call.Pipeline.DepthFormat = pass.Depth ? Format::Depth24Stencil8 : Format::Unknown;
        call.Pipeline.Blend = blend;
        call.State.Viewport = call.State.Scissor = { 0, 0, pass.Size.Width, pass.Size.Height };
        call.Textures[0].Target = source;
        call.Textures[1].Target = extra;
        for (auto& texture : std::span(call.Textures).first(2))
            texture.Sampler.U = texture.Sampler.V = AddressMode::ClampToEdge;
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
            layer.Temporary = recorder.CreateTarget({ layer.Size, colorFormat });
            if (!layer.Color || !layer.Depth || !layer.Temporary)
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
        Blur(glow, glow.Color, false);
        surface.Begin();
        return glow.Color;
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

    void SceneGlow::Blur(const Layer& layer, TargetHandle output, bool accumulate)
    {
        // USA 0x171C60 samples three bilinear taps along each axis at offsets of 0 and +/-7/6 texels.
        recorder.BeginPass(layer.Temporary, {}, layer.Size, false);
        Draw(blurShader, layer.Color, { 1.f, 0.f, 1.f, 0.f });
        recorder.BeginPass(output, {}, layer.Size, false);
        if (!accumulate)
        {
            Draw(blurShader, layer.Temporary, { 0.f, 1.f, 1.f, 0.f });
            return;
        }
        // Fuse the upsample and temporal blend at USA 0x177C13 and 0x177C42 into the final vertical pass.
        BlendState blend;
        blend.Enable = !fresh;
        fresh = false;
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        Draw(blurShader, layer.Temporary, { 0.f, 1.f, 0.6f, wide ? 1.f : 0.f }, blend, wide ? halo.Color : TargetHandle{});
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
        fresh |= cut;
        if (wide)
            Blur(halo, halo.Color, false);
        Blur(glow, history, true);
        return surface.Begin();
    }

    void SceneGlow::Composite(FrameSurface& surface, float blurAmount)
    {
        if (!history || surface.Begin() != size || surface.GetColorFormat() != colorFormat)
            return;
        BlendState blend;
        blend.Enable = true;
        blend.DestinationColor = BlendFactor::One;
        blend.WriteMask = 7;
        Draw(scaleShader, history, { 1.f / size.Width, 1.f / size.Height, 1.f }, blend);

        if (!(blurAmount > 0.f))
            return;
        // USA 0x1772E0 reuses the first colour target once the glow has been consumed.
        const auto scene = recorder.GetCurrentPass()->Color;
        recorder.BeginPass(glow.Color, {}, glow.Size, false);
        Draw(scaleShader, scene, { 1.f / glow.Size.Width, 1.f / glow.Size.Height, 1.f });
        Blur(glow, glow.Color, false);
        surface.Begin();
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        Draw(scaleShader, glow.Color, { 1.f / size.Width, 1.f / size.Height, std::min(1.f, blurAmount) }, blend);
    }
}
