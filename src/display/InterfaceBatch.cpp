#include <foundry/display/InterfaceBatch.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/d3d/SurfaceShape.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::display
{
    using namespace host::render;

    namespace
    {
        using black::Batch2D;
        using black::Draw2D;

        /// Grouping and colour source in USA 0x28B470. The quads share one indexed triangle list.
        struct Primitive
        {
            Topology Type;      ///< Assembly after conversion of quads to triangles.
            bool Textured;      ///< Modulate the tint by the material image.
            bool Quads = false; ///< Four consecutive vertices per rectangle.
        };

        /// USA 0x28B470 maps each of the eleven batch selectors to topology and texture operation.
        constexpr std::array<Primitive, 11> Primitives = { {
            { Topology::Lines, false },
            { Topology::Triangles, true, true },
            { Topology::Triangles, false, true },
            { Topology::TriangleStrip, true },
            { Topology::TriangleStrip, true },
            { Topology::TriangleStrip, false },
            { Topology::TriangleStrip, false },
            { Topology::Triangles, true },
            { Topology::Triangles, true },
            { Topology::Triangles, false },
            { Topology::Triangles, false },
        } };

        /// @return Triangle pairs for BLACK's clockwise rectangle order at USA 0xD6CB0.
        constexpr auto MakeIndices() noexcept
        {
            std::array<std::uint16_t, Batch2D::Capacity / 4 * 6> result;
            for (unsigned i = 0; i < Batch2D::Capacity / 4; ++i)
                for (unsigned j = 0; j < 6; ++j)
                {
                    constexpr std::array<unsigned, 6> Quad = { 0, 1, 2, 0, 2, 3 };
                    result[i * 6 + j] = static_cast<std::uint16_t>(i * 4 + Quad[j]);
                }
            return result;
        }

        constexpr auto Indices = MakeIndices();  ///< Shared topology for every quad run.
        constexpr float DepthRange = 16777215.f; ///< USA 0xD4E9F maps normalized depth into 24 bits.

        /// @param state BLACK's blend index and channel mask.
        /// @return Blend operation selected by the four tables read at USA 0xD5190.
        BlendState Blend(const black::InterfaceState& state) noexcept
        {
            BlendState result;
            result.Enable = true;
            result.WriteMask = state.Blend == 7 ? 8 : 7;
            if (!state.ColourWrite)
                result.WriteMask = 0;
            if (state.Blend == 3 || state.Blend == 7)
                return result;
            result.SourceColor = state.Blend < 4 ? BlendFactor::SourceAlpha : BlendFactor::DestinationAlpha;
            result.DestinationColor = BlendFactor::One;
            if (state.Blend == 0)
                result.DestinationColor = BlendFactor::InverseSourceAlpha;
            if (state.Blend == 4)
                result.DestinationColor = BlendFactor::InverseDestinationAlpha;
            if (state.Blend == 2 || state.Blend == 6)
                result.ColorOperation = BlendOperation::ReverseSubtract;
            return result;
        }

        /// Submit before changing any state used by the queued vertices.
        void Flush()
        {
            if (*Batch2D::VertexCount)
                Batch2D::Flush();
        }

        /// @param current Selected index in title memory.
        /// @param next Index supplied in ESI.
        void Select(std::uint32_t& current, std::uint32_t next)
        {
            if (current != next)
            {
                Flush();
                current = next;
            }
        }

        /// Start or finish a 2D layer without retaining its texture.
        void ResetMaterial()
        {
            *Draw2D::AppliedMaterial = 0;
            *Draw2D::Material = 0;
        }
    }

    InterfaceBatch::InterfaceBatch(Renderer& renderer, MaterialImages& materials) noexcept :
        recorder(renderer),
        images(materials)
    {
    }

    InterfaceBatch::~InterfaceBatch()
    {
        recorder.DestroyTarget(mask);
        recorder.DestroyBuffer(indices);
        recorder.DestroyShader(vertexShader);
        recorder.DestroyShader(fragmentShader);
    }

    void InterfaceBatch::SetShaders(ShaderHandle vertex, ShaderHandle fragment)
    {
        recorder.DestroyShader(vertexShader);
        recorder.DestroyShader(fragmentShader);
        vertexShader = vertex;
        fragmentShader = fragment;
    }

    bool InterfaceBatch::Install(HookGroup& hooks, host::d3d::Direct3D& device)
    {
        if (!vertexShader || !fragmentShader || !Draw2D::State || !Draw2D::Begin || !Draw2D::Restore || !Draw2D::End || !Draw2D::Clip ||
            !Draw2D::SetPrimitive || !Draw2D::SetAddressing || !Draw2D::SetFiltering || !Draw2D::SetBlend || !Draw2D::Material ||
            !Draw2D::AppliedMaterial || !Batch2D::Flush || !Batch2D::Primitive || !Batch2D::Vertices || !Batch2D::VertexCount)
            return false;
        hooks.HookFunction(Draw2D::Begin, [this](auto&)
        {
            Begin(*Draw2D::State);
            *Batch2D::VertexCount = 0;
            *Batch2D::Primitive = Primitives.size();
            ResetMaterial();
        });
        hooks.HookFunction(Draw2D::Restore, [](auto&)
        {
            // USA 0xD72AB invalidates the cache. Keep the texture already selected at 0x121A90.
            *Draw2D::AppliedMaterial = 0;
        });
        hooks.HookFunction(Draw2D::End, [](auto&)
        {
            Flush();
            Draw2D::State->Clip = Draw2D::ClipNone;
            ResetMaterial();
        });
        hooks.HookFunction(Draw2D::Clip, [this](auto&, GPointer<const std::array<float, 2>> most, GPointer<const std::array<float, 2>> least)
        {
            Flush();
            Clip(*Draw2D::State, *least, *most);
        });
        hooks.HookFunction(Draw2D::SetPrimitive, [](auto&, std::uint32_t value)
        {
            Select(*Batch2D::Primitive, value);
        });
        hooks.HookFunction(Draw2D::SetAddressing, [](auto&, std::uint32_t value)
        {
            Select(Draw2D::State->Addressing, value);
        });
        hooks.HookFunction(Draw2D::SetFiltering, [](auto&, std::uint32_t value)
        {
            Select(Draw2D::State->Filtering, value);
        });
        hooks.HookFunction(Draw2D::SetBlend, [](auto&, std::uint32_t value)
        {
            Select(Draw2D::State->Blend, value);
        });
        return hooks.HookFunction(Batch2D::Flush, [this, &device](auto&)
        {
            const auto count = std::exchange(*Batch2D::VertexCount, 0u);
            if (count && count <= Batch2D::Capacity)
                device.RecordFrame([&](auto& surface)
                {
                    Record(surface, *Draw2D::State, *Batch2D::Primitive, *Draw2D::Material, { Batch2D::Vertices.Get(), count });
                });
        });
    }

    void InterfaceBatch::Begin(black::InterfaceState& state) noexcept
    {
        constexpr auto Canvas = FrameSurface::Canvas;
        state.Projection = { 2.f / Canvas.Width, -2.f / Canvas.Height, 1.f, 0.f };
        state.Origin = {};
        state.Addressing = 1;
        state.Blend = 0;
        state.Clip = Draw2D::ClipNone;
        state.Filtering = 0;
        state.DepthTest = state.DepthWrite = 0;
        state.ColourWrite = 1;
        clearMask = true;
    }

    void InterfaceBatch::Clip(black::InterfaceState& state, const std::array<float, 2>& least, const std::array<float, 2>& most) noexcept
    {
        // USA 0xD4F29 rounds the first covered and last covered pixel before the inclusive XDK scissor.
        constexpr auto Canvas = FrameSurface::Canvas;
        clip = { std::trunc(least[0] + .5f), std::trunc(least[1] + .5f), std::trunc(most[0] - .5f) + 1.f, std::trunc(most[1] - .5f) + 1.f };
        state.Clip = most[0] > least[0] && most[1] > least[1] && FrameSurface::CanvasScissor(clip, Canvas).Width ? Draw2D::ClipRectangle : Draw2D::ClipEmpty;
    }

    bool InterfaceBatch::Record(FrameSurface& surface, const black::InterfaceState& state, std::uint32_t primitive, bjit::guest::Address texture, std::span<const Batch2D::Vertex> vertices)
    {
        if (!vertexShader || !fragmentShader || primitive >= Primitives.size() || state.Blend >= 8 || state.Clip == Draw2D::ClipEmpty || vertices.size() > Batch2D::Capacity)
            return false;
        const auto mode = Primitives[primitive];
        if (vertices.size() < (mode.Type == Topology::Lines ? 2u : 3u) || (mode.Quads && vertices.size() % 4))
            return false;
        const auto size = surface.BeginInterface();
        if (!size.Width)
            return false;
        DrawCall call;
        call.State.Viewport = { 0, 0, size.Width, size.Height };
        call.State.Scissor = state.Clip == Draw2D::ClipRectangle ? FrameSurface::CanvasScissor(clip, size) : call.State.Viewport;
        if (!call.State.Scissor.Width || !call.State.Scissor.Height)
            return false;
        auto& pipeline = call.Pipeline;
        pipeline.VertexShader = vertexShader;
        pipeline.FragmentShader = fragmentShader;
        pipeline.ColorFormat = surface.GetColorFormat();
        pipeline.PrimitiveTopology = mode.Type;
        pipeline.Blend = Blend(state);
        pipeline.AttributeCount = 3;
        pipeline.BindingCount = 1;
        pipeline.Attributes[0] = { .Location = 0, .Format = { VertexComponent::Float32, 2 }, .Offset = offsetof(Batch2D::Vertex, X) };
        pipeline.Attributes[1] = { .Location = 1, .Format = { VertexComponent::Float32, 2 }, .Offset = offsetof(Batch2D::Vertex, U) };
        pipeline.Attributes[2] = { .Location = 2, .Format = { VertexComponent::UNorm8, 4 }, .Offset = offsetof(Batch2D::Vertex, Colour) };
        pipeline.Bindings[0] = { .Stride = sizeof(Batch2D::Vertex) };
        call.Vertices[0] = std::as_bytes(vertices);
        const bool sampled = mode.Textured && texture && state.ColourWrite;
        float u = 1.f;
        float v = 1.f;
        CanvasMaterial material;
        if (sampled)
        {
            const GPointer<const host::d3d::layout::Texture> header(texture);
            auto& image = call.Textures[0];
            material = images.ResolveCanvas(header);
            material.Bind(call);
            if (!image.Texture)
                return false;
            if (!material.Fragment && header->Size)
            {
                // Linear textures use pixel coordinates. Ignore any row padding when normalizing.
                const auto shape = host::d3d::SurfaceShape::Linear(header->Size);
                u = 1.f / static_cast<float>(shape.Width);
                v = 1.f / static_cast<float>(shape.Height);
            }
            if (!material.Fragment)
            {
                image.Sampler.U = state.Addressing & 1 ? AddressMode::Repeat : AddressMode::ClampToEdge;
                image.Sampler.V = state.Addressing & 2 ? AddressMode::Repeat : AddressMode::ClampToEdge;
                if (state.Filtering)
                    image.Sampler.Minify = image.Sampler.Magnify = Filter::Nearest;
            }
        }
        const auto& main = *recorder.GetCurrentPass();
        if (state.DepthWrite || state.DepthTest)
        {
            if (maskSize != size)
            {
                recorder.DestroyTarget(mask);
                mask = {};
                maskSize = size;
            }
            if (!mask)
            {
                mask = recorder.CreateTarget({ size, Format::Depth24Stencil8 });
                if (!mask)
                    return false;
                clearMask = true;
            }
            const auto color = main.Color;
            recorder.BeginPass(color, mask, size, true);
            if (std::exchange(clearMask, false))
                recorder.Clear({ .Depth = true, .DepthValue = 0.f, .Area = call.State.Viewport });
            call.State.DepthTest = true;
            call.State.DepthWrite = state.DepthWrite;
            call.State.DepthCompare = state.DepthTest ? CompareOperation::LessEqual : CompareOperation::Always;
        }
        pipeline.DepthFormat = recorder.GetCurrentPass()->Depth ? Format::Depth24Stencil8 : Format::Unknown;
        constexpr auto Canvas = FrameSurface::Canvas;
        const std::array constants = { 2.f / Canvas.Width, 2.f / Canvas.Height, state.DepthTest || state.DepthWrite ? std::clamp(state.Depth / DepthRange, 0.f, 1.f) : 0.f, sampled ? 1.f : 0.f, u, v };
        call.VertexUniforms = { std::as_bytes(std::span(constants)) };
        call.Count = static_cast<std::uint32_t>(vertices.size());
        if (mode.Quads)
        {
            const IndexedDraw range = { call.Count / 4 * 6 };
            if (!indices && recorder.GetCapabilities().Buffers)
            {
                indices = recorder.CreateBuffer(sizeof(Indices));
                if (indices)
                    recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Indices)));
            }
            if (indices)
            {
                recorder.Draw(call, { indices, std::span(&range, 1) });
                return true;
            }
            call.Count = range.Count;
            call.Indices = std::as_bytes(std::span(Indices).first(range.Count));
        }
        recorder.Draw(call);
        return true;
    }
}
