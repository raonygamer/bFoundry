#include <foundry/display/CameraFilter.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    using namespace host::render;

    CameraFilter::CameraFilter(Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    CameraFilter::~CameraFilter()
    {
        recorder.DestroyTarget(reduced);
        SetShaders({}, {}, {});
    }

    void CameraFilter::SetShaders(ShaderHandle vertex, ShaderHandle reduce, ShaderHandle composite) noexcept
    {
        recorder.DestroyShader(coordinates);
        recorder.DestroyShader(reduction);
        recorder.DestroyShader(composition);
        coordinates = vertex;
        reduction = reduce;
        composition = composite;
    }

    bool CameraFilter::Record(FrameSurface& surface, const std::array<float, 4>& projection, float intensity, std::array<float, 2> bounds)
    {
        if (!(intensity > Threshold) || !coordinates || !reduction || !composition || &surface.GetRenderer() != &recorder)
            return false;
        if (!(bounds[0] >= 0.f && bounds[0] < bounds[1] && bounds[1] <= 1.f) || projection[2] <= 0.f || projection[3] <= 0.f ||
            !std::ranges::all_of(projection, [](float value)
        {
            return std::isfinite(value);
        }))
            return false;
        const auto full = surface.Begin();
        if (!full.Width)
            return false;
        const Extent requested = { std::max(1u, full.Width / 2), std::max(1u, full.Height / 2) };
        if (requested != size || colorFormat != surface.GetColorFormat())
        {
            recorder.DestroyTarget(reduced);
            reduced = {};
            size = requested;
            colorFormat = surface.GetColorFormat();
        }
        if (!reduced)
            reduced = recorder.CreateTarget({ size, colorFormat });
        if (!reduced)
            return false;

        // USA 0x173D4F and 0x174F37 truncate the vertex alpha to a byte.
        const float opacity = std::floor(std::min(intensity, 1.f) * 255.f) / 255.f;
        std::array parameters = { projection[0], projection[1], projection[2], projection[3], bounds[0], bounds[1], opacity, 1.f };
        DrawCall call;
        call.Pipeline.VertexShader = coordinates;
        call.Pipeline.FragmentShader = reduction;
        call.Pipeline.ColorFormat = colorFormat;
        call.Pipeline.DepthFormat = Format::Unknown;
        call.State.Viewport = call.State.Scissor = { 0, 0, size.Width, size.Height };
        call.VertexUniforms = { std::as_bytes(std::span(parameters)) };
        call.Count = 3;
        auto& image = call.Textures[0];
        image.Sampler.U = image.Sampler.V = AddressMode::ClampToEdge;
        image.Sampler.Minify = image.Sampler.Magnify = Filter::Linear;
        image.Target = recorder.GetCurrentPass()->Color;
        recorder.BeginPass(reduced, {}, size, false);
        recorder.Draw(call);

        surface.Begin();
        parameters[7] = 0.f;
        image.Target = reduced;
        call.Pipeline.FragmentShader = composition;
        call.Pipeline.DepthFormat = Format::Depth24Stencil8;
        call.Pipeline.Blend = {
            .Enable = opacity < 1.f,
            .SourceColor = BlendFactor::SourceAlpha,
            .DestinationColor = BlendFactor::InverseSourceAlpha,
            .WriteMask = 7,
        };
        call.State.Viewport = call.State.Scissor = { 0, 0, full.Width, full.Height };
        recorder.Draw(call);
        return true;
    }
}
