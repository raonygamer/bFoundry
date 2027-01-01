#include <foundry/host/render/FrameSurface.hpp>

#include <foundry/host/render/NativeDraw.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::host::render
{
    namespace
    {
        /// Runtime canvases use the logical title surface independently of the output aspect.
        constexpr Extent Canvas = { 640, 480 };
    }

    FrameSurface::FrameSurface(Renderer& recorder) noexcept :
        renderer(recorder)
    {
    }

    FrameSurface::~FrameSurface()
    {
        if (active)
            renderer.EndPass();
        for (const auto& image : images)
            renderer.DestroyTexture({ image.first });
        renderer.DestroyTarget(depth);
        renderer.DestroyTarget(color);
    }

    Extent FrameSurface::Begin()
    {
        if (!active)
        {
            const auto limit = std::max(1u, renderer.GetCapabilities().MaxTargetSize);
            const auto wanted = height.load(std::memory_order_relaxed);
            const auto ratio = renderer.GetDisplayAspect();
            const float aspect = std::isfinite(ratio) && ratio > 0 ? ratio : float(Canvas.Width) / Canvas.Height;
            const auto maximum = static_cast<std::uint32_t>(limit / std::max(1.f, aspect));
            const auto rows = std::clamp(wanted ? wanted : Canvas.Height, 1u, std::max(1u, maximum));
            const auto columns = std::clamp(std::round(rows * aspect), 1.f, static_cast<float>(limit));
            const Extent requested = { static_cast<std::uint32_t>(columns), rows };
            if (requested != size)
            {
                renderer.DestroyTarget(depth);
                renderer.DestroyTarget(color);
                size = requested;
                color = renderer.CreateTarget({ size, Format::BGRA8 });
                depth = renderer.CreateTarget({ size, Format::Depth24Stencil8 });
            }
            renderer.BeginPass(color, depth, size, true);
            renderer.Clear({ .Color = true, .Depth = true, .Stencil = true, .ColorValue = { 0, 0, 0, 1 }, .Area = { 0, 0, size.Width, size.Height } });
            active = true;
        }
        else if (const auto* pass = renderer.GetCurrentPass(); !pass || pass->Color != color || pass->Depth != depth)
        {
            renderer.BeginPass(color, depth, size, true);
        }
        return size;
    }

    void FrameSurface::Present()
    {
        if (!active && (!repeat || !color))
            Begin();
        renderer.Present(color, size, Format::BGRA8, !std::exchange(repeat, false), {}, curve);
        active = false;
        submitted.fetch_add(1, std::memory_order_release);
    }

    void FrameSurface::SetImageShaders(ShaderHandle vertex, ShaderHandle fragment) noexcept
    {
        imageVertex = vertex;
        imageFragment = fragment;
    }

    std::uint32_t FrameSurface::CreateImage(Extent extent)
    {
        const auto limit = renderer.GetCapabilities().MaxTargetSize;
        if (!extent.Width || !extent.Height || extent.Width > limit || extent.Height > limit)
            return 0;
        const auto texture = renderer.CreateTexture({ .Size = extent });
        if (texture)
            images.emplace(texture.Value, extent);
        return texture.Value;
    }

    void FrameSurface::UpdateImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t pitch)
    {
        const auto it = images.find(image);
        if (it != images.end() && pitch && pitch / 4 >= it->second.Width && texels.size() / pitch >= it->second.Height)
            renderer.UpdateTexture({ image }, 0, 0, texels, pitch);
    }

    void FrameSurface::DestroyImage(std::uint32_t image)
    {
        if (images.erase(image))
            renderer.DestroyTexture({ image });
    }

    void FrameSurface::DrawImage(std::uint32_t image, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode)
    {
        if (!imageVertex || !imageFragment || triangles.size() < 3 || !images.contains(image))
            return;
        const auto target = Begin();
        const auto edge = [](float position, std::uint32_t logical, std::uint32_t pixels)
        {
            return std::isfinite(position) ? static_cast<std::int32_t>(std::round(std::clamp(position / logical, 0.f, 1.f) * pixels)) : 0;
        };
        const auto left = edge(clip.Left, Canvas.Width, target.Width);
        const auto right = edge(clip.Right, Canvas.Width, target.Width);
        const auto top = edge(clip.Top, Canvas.Height, target.Height);
        const auto bottom = edge(clip.Bottom, Canvas.Height, target.Height);
        if (right <= left || bottom <= top)
            return;
        const Rect scissor = { left, top, static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top) };
        DrawCall call;
        std::array<float, 4> mapping;
        PrepareNativeDraw(call, mapping, imageVertex, imageFragment, Format::BGRA8, Format::Depth24Stencil8, target, Canvas, scissor, triangles, { image });
        call.State.DepthTest = depthMode != NativeDepth::Overlay;
        call.State.DepthWrite = depthMode == NativeDepth::Write;
        renderer.Draw(call);
    }
}
