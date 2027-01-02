#include <foundry/display/CameraFilter.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    using namespace host::render;

    namespace
    {
        /// Unfiltered scene.
        constexpr Identifier Scene = Identifier("foundry:scene");
        /// Half-resolution radial samples.
        constexpr Identifier Reduced = Identifier("foundry:camera_reduced");
        /// Full-resolution camera result.
        constexpr Identifier Result = Identifier("foundry:camera_composite");
    }

    CameraFilter::CameraFilter(Renderer& renderer) noexcept :
        recorder(renderer),
        graph(renderer)
    {
    }

    CameraFilter::~CameraFilter()
    {
        SetShaders({}, {}, {});
    }

    void CameraFilter::SetShaders(ShaderHandle vertex, ShaderHandle reduce, ShaderHandle composite)
    {
        if (vertex && reduce && composite)
        {
            const std::array passes = {
                graphics::FilterPass{ Result, { Reduced }, composite },
                graphics::FilterPass{ Reduced, { Scene }, reduce, 2 }
            };
            if (!graph.Compile(std::array{ graphics::FilterInput{ Scene } }, passes, std::array{ Result }))
            {
                recorder.DestroyShader(vertex);
                recorder.DestroyShader(reduce);
                recorder.DestroyShader(composite);
                return;
            }
        }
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
        if (!surface.Begin().Width)
            return false;
        const std::array inputs = { recorder.GetCurrentPass()->Color };
        // USA 0x173D4F and 0x174F37 truncate the vertex alpha to a byte.
        const float opacity = std::floor(std::min(intensity, 1.f) * 255.f) / 255.f;
        std::array parameters = { projection[0], projection[1], projection[2], projection[3], bounds[0], bounds[1], opacity, 1.f };
        auto composite = parameters;
        composite[7] = 0.f;
        const std::array blocks = {
            graphics::FilterParameters{ .Vertex = { std::as_bytes(std::span(composite)) } },
            graphics::FilterParameters{ .Vertex = { std::as_bytes(std::span(parameters)) } }
        };
        const BlendState blend = {
            .Enable = opacity < 1.f,
            .SourceColor = BlendFactor::SourceAlpha,
            .DestinationColor = BlendFactor::InverseSourceAlpha,
            .WriteMask = 7,
        };
        return graph.Record(surface, { .Output = Result, .Vertex = coordinates, .Inputs = inputs, .Parameters = blocks, .Blend = blend });
    }
}
