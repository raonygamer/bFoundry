#include <foundry/host/render/FrameSurface.hpp>

#include <foundry/host/render/NativeDraw.hpp>
#include <foundry/host/render/Picture.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace foundry::host::render
{
    FrameSurface::FrameSurface(Renderer& recorder) noexcept :
        renderer(recorder)
    {
    }

    FrameSurface::~FrameSurface()
    {
        if (active)
            renderer.EndPass();
        for (const auto& image : images)
            renderer.DestroyTexture(image.second.Texture);
        for (const auto& slot : transients)
            renderer.DestroyTarget(slot.Image);
        renderer.DestroyTarget(motion);
        Release(foreground);
        Release(scene);
    }

    void FrameSurface::Release(Attachments& targets)
    {
        renderer.DestroyTarget(targets.Alternate);
        renderer.DestroyTarget(targets.Depth);
        renderer.DestroyTarget(targets.Color);
        targets = {};
    }

    bool FrameSurface::Prepare(Attachments& targets, Extent requested)
    {
        if (targets.Size != requested)
        {
            Release(targets);
            targets.Size = requested;
        }
        if (!targets.Color)
            targets.Color = renderer.CreateTarget({ requested, colorFormat });
        return bool(targets.Color);
    }

    bool FrameSurface::Admit()
    {
        if (reserved || rejected)
            return reserved;
        // Allow one simulation tick of backpressure when the two frame slots are occupied.
        // Keep the title clock and input responsive even if the display stops accepting frames.
        constexpr auto Budget = std::chrono::seconds(1) / 30.0;
        rejected = !renderer.TryBeginFrame(std::chrono::duration_cast<std::chrono::nanoseconds>(Budget));
        reserved = !rejected;
        return reserved;
    }

    Extent FrameSurface::Start(bool overlay)
    {
        if (!Admit())
            return {};
        // Keep occasional effects warm, but release dormant resolution classes in command order.
        std::erase_if(transients, [&](const auto& slot)
        {
            if (picture - slot.Last <= 60)
                return false;
            renderer.DestroyTarget(slot.Image);
            return true;
        });
        const auto& capabilities = renderer.GetCapabilities();
        const auto format = deepColor.load(std::memory_order_relaxed) ? capabilities.TitleColor : Format::BGRA8;
        if (colorFormat != format)
        {
            for (auto* targets : { &scene, &foreground })
            {
                renderer.DestroyTarget(targets->Alternate);
                renderer.DestroyTarget(targets->Color);
                targets->Alternate = {};
                targets->Color = {};
            }
            colorFormat = format;
        }
        const auto limit = std::max(1u, capabilities.MaxTargetSize);
        const auto wanted = height.load(std::memory_order_relaxed);
        const auto ratio = renderer.GetDisplayAspect();
        const float aspect = std::isfinite(ratio) && ratio > 0 ? ratio : float(Canvas.Width) / Canvas.Height;
        const auto maximum = static_cast<std::uint32_t>(limit / std::max(1.f, aspect));
        const auto rows = std::clamp(wanted ? wanted : Canvas.Height, 1u, std::max(1u, maximum));
        const auto columns = std::clamp(std::round(rows * aspect), 1.f, static_cast<float>(limit));
        const Extent requested = { static_cast<std::uint32_t>(columns), rows };
        auto drawable = output.load(std::memory_order_relaxed);
        drawable.Width = std::min(drawable.Width, limit);
        drawable.Height = std::min(drawable.Height, limit);
        fitted = FitPicture(drawable, aspect);
        sourceDepth = {};
        depth = {};
        const bool requestedMotion = !overlay && (renderer.NeedsVelocity() || (filterVelocity && capabilities.Velocity));
        if (motion && (!requestedMotion || scene.Size != requested))
        {
            renderer.DestroyTarget(motion);
            motion = {};
        }
        if (overlay && fitted.Width && Prepare(foreground, fitted))
            current = &foreground;
        else
        {
            if (!Prepare(scene, requested))
                return {};
            if (!scene.Depth)
                scene.Depth = renderer.CreateTarget({ requested, Format::Depth24Stencil8 });
            if (!scene.Depth)
                return {};
            current = &scene;
            depth = scene.Depth;
            if (requestedMotion)
            {
                if (!motion)
                    motion = renderer.CreateTarget({ requested, Format::RGBA16Float });
                velocity = motion;
            }
        }
        const auto size = current->Size;
        renderer.BeginPass(current->Color, depth, size, true, {}, {}, velocity);
        renderer.Clear({ .Color = true, .Depth = bool(depth), .Stencil = bool(depth), .ColorValue = { 0, 0, 0, 1 }, .Velocity = bool(velocity), .Area = { 0, 0, size.Width, size.Height } });
        active = true;
        return size;
    }

    void FrameSurface::Resume()
    {
        const auto* pass = renderer.GetCurrentPass();
        if (!pass || pass->Color != current->Color || pass->Depth != depth || pass->Velocity != velocity)
            renderer.BeginPass(current->Color, depth, current->Size, true, {}, {}, velocity);
    }

    TargetHandle FrameSurface::GetTransient(Extent size, std::uint32_t divisor, std::size_t index)
    {
        if (!active || !size.Width || !size.Height || !divisor)
            return {};
        auto slot = std::ranges::find_if(transients, [&](const auto& item)
        {
            return item.Divisor == divisor && item.Index == index;
        });
        if (slot == transients.end())
            slot = transients.insert(slot, { size, colorFormat, divisor, index, {}, picture });
        if (slot->Size != size || slot->Color != colorFormat)
        {
            renderer.DestroyTarget(slot->Image);
            *slot = { size, colorFormat, divisor, index, {}, picture };
        }
        if (!slot->Image)
            slot->Image = renderer.CreateTarget({ size, colorFormat });
        slot->Last = picture;
        return slot->Image;
    }

    bool FrameSurface::BeginReplacement(std::array<TargetHandle, binding::TextureSlots> reads)
    {
        if (!active || current != &scene)
            return false;
        if (!scene.Alternate)
            scene.Alternate = renderer.CreateTarget({ scene.Size, colorFormat });
        if (!scene.Alternate || std::ranges::contains(reads, scene.Alternate))
            return false;
        std::swap(scene.Color, scene.Alternate);
        renderer.BeginPass(scene.Color, {}, scene.Size, false, {}, {}, {}, reads);
        return true;
    }

    Extent FrameSurface::Begin()
    {
        if (!active)
            return Start(false);
        const auto size = current->Size;
        if (!depth)
        {
            // Foreground-only pictures and ordinary HUD draws need no depth attachment.
            if (!current->Depth)
                current->Depth = renderer.CreateTarget({ size, Format::Depth24Stencil8 });
            if (!current->Depth)
                return {};
            depth = current->Depth;
            renderer.BeginPass(current->Color, depth, size, true, {}, {}, velocity);
            renderer.Clear({ .Depth = !sourceDepth, .Stencil = true, .Area = { 0, 0, size.Width, size.Height } });
            if (sourceDepth)
                ScaleDepth(renderer, filterVertex, depthShader, sourceDepth, size, false);
        }
        else
            Resume();
        return size;
    }

    SceneInfo FrameSurface::Publish()
    {
        const auto result = renderer.BeforeInterface(scene.Color, scene.Size, {}, scene.Depth, velocity);
        velocity = {};
        return result;
    }

    void FrameSurface::Resolve()
    {
        const auto resolve = Publish();
        renderer.BeginPass(foreground.Color, {}, fitted, true, resolve);
        constexpr std::array<NativeVertex, 3> Triangle = { { { 0, 0, 0, 0 }, { 2.f * Canvas.Width, 0, 2, 0 }, { 0, 2.f * Canvas.Height, 0, 2 } } };
        DrawCall call;
        std::array<float, 4> mapping;
        PrepareNativeDraw(call, mapping, imageVertex, imageFragment, colorFormat, Format::Unknown, fitted, Canvas, { 0, 0, fitted.Width, fitted.Height }, Triangle, {});
        call.Pipeline.Blend = {};
        call.Textures[0].Target = scene.Color;
        renderer.Draw(call);
        // Observers may replace this entire pass. Always submit the interface in its own pass.
        renderer.EndPass();
        sourceDepth = scene.Depth;
        depth = {};
        current = &foreground;
    }

    Extent FrameSurface::BeginInterface()
    {
        if (!active)
            return Start(true);
        if (current == &scene && (fitted.Width > scene.Size.Width || fitted.Height > scene.Size.Height) &&
            imageVertex && imageFragment && filterVertex && depthShader && Prepare(foreground, fitted))
            Resolve();
        else if (velocity)
            Publish();
        Resume();
        return current->Size;
    }

    bool FrameSurface::ApplyFilter(ShaderHandle fragment, UniformData parameters, std::span<const TextureBinding> inputs)
    {
        DrawCall call;
        if (!filterVertex || !fragment || inputs.size() >= call.Textures.size())
            return false;
        if (!active && !Begin().Width)
            return false;
        auto& [size, color, storedDepth, alternate] = *current;
        for (const auto& input : inputs)
            if (input.Target && (input.Target == depth || input.Target == alternate || input.Target == velocity))
                return false;
        if (!alternate)
        {
            alternate = renderer.CreateTarget({ size, colorFormat });
            if (!alternate)
                return false;
        }

        call.Pipeline.VertexShader = filterVertex;
        call.Pipeline.FragmentShader = fragment;
        call.Pipeline.ColorFormat = colorFormat;
        call.Pipeline.DepthFormat = depth ? Format::Depth24Stencil8 : Format::Unknown;
        call.State.Viewport = call.State.Scissor = { 0, 0, size.Width, size.Height };
        call.FragmentUniforms = parameters;
        call.Textures[0].Target = color;
        std::ranges::copy(inputs, call.Textures.begin() + 1);
        call.Count = 3;
        std::swap(color, alternate);
        renderer.BeginPass(color, depth, size, true, {}, {}, velocity);
        renderer.Draw(call);
        return true;
    }

    void FrameSurface::Present()
    {
        if (!active && (!repeat || !current->Color))
            Begin();
        if (velocity)
            Publish();
        if (active && !repeat)
            ++picture;
        if (Admit())
            renderer.Present(current->Color, current->Size, colorFormat, !repeat, {}, curve);
        else
            skipped.fetch_add(1, std::memory_order_relaxed);
        active = false;
        filterVelocity = false;
        repeat = false;
        rejected = false;
        reserved = false;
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
        const auto id = nextImage++;
        images.emplace(id, Image{ extent, {}, {} });
        return id;
    }

    void FrameSurface::UpdateImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t pitch)
    {
        const auto it = images.find(image);
        if (it == images.end())
            return;
        auto& entry = it->second;
        const auto extent = entry.Size;
        if (!pitch || pitch / 4 < extent.Width || texels.size() / pitch < extent.Height)
            return;
        if (!Admit())
        {
            // A persistent update survives a skipped picture. Supersede it in place so a stalled
            // compositor cannot enqueue another frame's worth of uploads on every simulation tick.
            const std::size_t row = std::size_t(extent.Width) * 4;
            entry.Pending.resize(row * extent.Height);
            for (std::size_t y = 0; y < extent.Height; ++y)
                std::memcpy(entry.Pending.data() + y * row, texels.data() + y * pitch, row);
            return;
        }
        if (!entry.Texture)
            entry.Texture = renderer.CreateTexture({ .Size = extent });
        renderer.UpdateTexture(entry.Texture, 0, 0, texels.first(std::size_t(pitch) * extent.Height), pitch);
        entry.Pending.clear();
    }

    void FrameSurface::DestroyImage(std::uint32_t image)
    {
        if (const auto it = images.find(image); it != images.end())
        {
            renderer.DestroyTexture(it->second.Texture);
            images.erase(it);
        }
    }

    void FrameSurface::DrawImage(std::uint32_t image, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode)
    {
        const auto it = images.find(image);
        if (!imageVertex || !imageFragment || triangles.size() < 3 || it == images.end())
            return;
        if (!Admit())
            return;
        auto& entry = it->second;
        if (!entry.Pending.empty())
            UpdateImage(image, entry.Pending, entry.Size.Width * 4);
        DrawTexture(entry.Texture, triangles, clip, depthMode);
    }

    Rect FrameSurface::CanvasScissor(NativeClip clip, Extent target) noexcept
    {
        const auto edge = [](float position, std::uint32_t logical, std::uint32_t pixels)
        {
            return std::isfinite(position) ? static_cast<std::int32_t>(std::round(std::clamp(position / logical, 0.f, 1.f) * pixels)) : 0;
        };
        const auto left = edge(clip.Left, Canvas.Width, target.Width);
        const auto right = edge(clip.Right, Canvas.Width, target.Width);
        const auto top = edge(clip.Top, Canvas.Height, target.Height);
        const auto bottom = edge(clip.Bottom, Canvas.Height, target.Height);
        if (right <= left || bottom <= top)
            return {};
        return { left, top, static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top) };
    }

    void FrameSurface::DrawTexture(TextureHandle texture, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode)
    {
        DrawMaterial({ texture, {} }, triangles, clip, depthMode);
    }

    void FrameSurface::DrawMaterial(const CanvasMaterial& material, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode)
    {
        if (!material.Texture || !imageVertex || (!material.Fragment && !imageFragment) || triangles.size() < 3)
            return;
        const auto target = depthMode == NativeDepth::Overlay ? BeginInterface() : Begin();
        if (!target.Width)
            return;
        const auto scissor = CanvasScissor(clip, target);
        if (!scissor.Width || !scissor.Height)
            return;
        DrawCall call;
        std::array<float, 4> mapping;
        PrepareNativeDraw(call, mapping, imageVertex, imageFragment, colorFormat, depth ? Format::Depth24Stencil8 : Format::Unknown, target, Canvas, scissor, triangles, material.Texture);
        material.Bind(call);
        call.State.DepthTest = depthMode != NativeDepth::Overlay;
        call.State.DepthWrite = depthMode == NativeDepth::Write;
        renderer.Draw(call);
    }
}
