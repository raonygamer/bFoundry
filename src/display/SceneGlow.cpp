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

        /// Full-resolution light and particle colour.
        constexpr Identifier Emission = Identifier("foundry:emission");
        /// First full-resolution blur axis.
        constexpr Identifier AcrossEmission = Identifier("foundry:emission_horizontal");
        /// Full-resolution history update without a halo.
        constexpr Identifier Sharp = Identifier("foundry:sharp_glow");
        /// Full-resolution history update with a halo.
        constexpr Identifier SharpWide = Identifier("foundry:sharp_glow_halo");

        /// Accumulated light from the current resolve.
        constexpr Identifier History = Identifier("foundry:glow_history");
        /// Scene after full-resolution particles and additive glow.
        constexpr Identifier Scene = Identifier("foundry:lit_scene");
        /// Add accumulated light to the particle view.
        constexpr Identifier Add = Identifier("foundry:add_glow");
        /// Quarter-resolution scene.
        constexpr Identifier Reduced = Identifier("foundry:scene_reduced");
        /// First axis of the scene filter.
        constexpr Identifier AcrossScene = Identifier("foundry:scene_horizontal");
        /// Second axis of the scene filter.
        constexpr Identifier DownScene = Identifier("foundry:scene_vertical");
        /// Upsampled screen effect.
        constexpr Identifier CompositeScene = Identifier("foundry:scene_composite");

        /// The first two stages also work when only the reflection blur program is available.
        constexpr std::size_t ReflectionPasses = 2;

        /// Last three stages require the optional full-resolution program.
        constexpr std::size_t SharpPasses = 3;

        /// @param size Scene size.
        /// @param divisor Reduction in each dimension.
        /// @return Nonempty layer extent.
        Extent Reduce(Extent size, unsigned divisor)
        {
            return { std::max(1u, size.Width / divisor), std::max(1u, size.Height / divisor) };
        }

        /// @param values Filter constants borrowed until recording returns.
        /// @return Fragment parameter block.
        graphics::FilterParameters Block(std::span<const float, 4> values)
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
        Reset();
        SetShaders({}, {});
    }

    void SceneGlow::Reset()
    {
        recorder.DestroyTarget(emission);
        emission = {};
        Release(glow);
        Release(halo);
        recorder.DestroyTarget(history);
        history = {};
        sceneDepth = {};
        size = {};
        resolved = false;
        fresh = true;
        wide = false;
    }

    void SceneGlow::SetStyle(GlowStyle requested) noexcept
    {
        if (style != requested)
        {
            style = requested;
            resolved = false;
            fresh = true;
        }
    }

    void SceneGlow::SetShaders(ShaderHandle blur, ShaderHandle scale)
    {
        SetShaders(blur, scale, {});
    }

    void SceneGlow::SetShaders(ShaderHandle blur, ShaderHandle scale, ShaderHandle sharp)
    {
        if (blur)
        {
            const std::array inputs = { graphics::FilterInput{ Light, 4 }, graphics::FilterInput{ Halo, 8 }, graphics::FilterInput{ History }, graphics::FilterInput{ Scene }, graphics::FilterInput{ Emission } };
            const std::array passes = {
                graphics::FilterPass{ Horizontal, { Light }, blur, 4 },
                graphics::FilterPass{ Blurred, { Horizontal }, blur, 4 },
                graphics::FilterPass{ WideHorizontal, { Halo }, blur, 8 },
                graphics::FilterPass{ WideVertical, { WideHorizontal }, blur, 8 },
                graphics::FilterPass{ Narrow, { Horizontal }, blur, 4 },
                graphics::FilterPass{ Wide, { Horizontal, WideVertical }, blur, 4 },
                graphics::FilterPass{ Add, { History }, scale },
                graphics::FilterPass{ Reduced, { Scene }, scale, 4 },
                graphics::FilterPass{ AcrossScene, { Reduced }, blur, 4 },
                graphics::FilterPass{ DownScene, { AcrossScene }, blur, 4 },
                graphics::FilterPass{ CompositeScene, { DownScene }, scale },
                graphics::FilterPass{ AcrossEmission, { Emission }, sharp },
                graphics::FilterPass{ Sharp, { AcrossEmission }, sharp },
                graphics::FilterPass{ SharpWide, { AcrossEmission, WideVertical }, sharp }
            };
            // A reflection can run with the blur program alone.
            const std::array outputs = { Blurred, Narrow, Wide, Add, CompositeScene, Sharp, SharpWide };
            const auto stages = sharp ? passes.size() : passes.size() - SharpPasses;
            const auto results = sharp ? outputs.size() : outputs.size() - 2;
            const bool installed = scale ? graph.Compile(inputs, std::span(passes).first(stages), std::span(outputs).first(results)) : graph.Compile(inputs, std::span(passes).first(ReflectionPasses), std::span(outputs).first(1));
            if (!installed)
            {
                recorder.DestroyShader(blur);
                recorder.DestroyShader(scale);
                recorder.DestroyShader(sharp);
                return;
            }
        }
        recorder.DestroyShader(blurShader);
        recorder.DestroyShader(scaleShader);
        recorder.DestroyShader(sharpShader);
        sharpShader = sharp;
        blurShader = blur;
        scaleShader = scale;
    }

    void SceneGlow::Release(Layer& layer)
    {
        recorder.DestroyTarget(layer.Depth);
        recorder.DestroyTarget(layer.Color);
        layer = {};
    }

    Extent SceneGlow::Open(Layer& layer, Extent extent)
    {
        if (!layer.Color)
            layer.Color = recorder.CreateTarget({ extent, colorFormat });
        if (!layer.Depth)
            layer.Depth = recorder.CreateTarget({ extent, Format::Depth24Stencil8 });
        if (!layer.Color || !layer.Depth)
        {
            Release(layer);
            return {};
        }
        recorder.BeginPass(layer.Color, layer.Depth, extent, false);
        if (sceneDepth)
            ScaleDepth(recorder, vertex, depthShader, sceneDepth, extent, true);
        else
            recorder.Clear({ .Color = true, .Depth = true, .Stencil = true, .Area = { 0, 0, extent.Width, extent.Height } });
        return extent;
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
            Reset();
            size = requested;
            quarter = Reduce(size, 4);
            colorFormat = surface.GetColorFormat();
        }
        sceneDepth = shareDepth ? recorder.GetCurrentPass()->Depth : TargetHandle{};
        resolved = false;
        wide = false;
        if (!shareDepth)
            return Open(glow, quarter);
        if (!sceneDepth)
            return {};

        // Select storage before opening the pass. Only a change of raster invalidates its allocation.
        const bool full = style == GlowStyle::Sharp && sharpShader;
        if (full != bool(emission))
        {
            if (full)
                emission = recorder.CreateTarget({ size, colorFormat });
            else
            {
                recorder.DestroyTarget(emission);
                emission = {};
            }
            recorder.DestroyTarget(history);
            history = {};
            fresh = true;
        }
        if (emission)
        {
            recorder.BeginPass(emission, sceneDepth, size, false);
            recorder.Clear({ .Color = true, .Area = { 0, 0, size.Width, size.Height } });
            return size;
        }
        const auto extent = Open(glow, quarter);
        if (!extent.Width)
            sceneDepth = {};
        return extent;
    }

    Extent SceneGlow::BeginHalo()
    {
        if (!sceneDepth)
            return {};
        const auto extent = Open(halo, Reduce(size, 8));
        wide = extent.Width != 0;
        return extent;
    }

    bool SceneGlow::Filter(FrameSurface& surface, Identifier output, TargetHandle destination, BlendState blend, float opacity)
    {
        // USA 0x177C13 and 0x177C42 combine halo upsampling and temporal blending on the last axis.
        static constexpr std::array Across = { 1.f, 0.f, 1.f, 0.f };
        static constexpr std::array Down = { 0.f, 1.f, 1.f, 0.f };
        // Only emission uses the title's filter footprint. Reflections and screen blur share the program.
        const bool original = output == Narrow || output == Wide;
        constexpr auto Canvas = FrameSurface::Canvas;
        const float x = original ? std::max(1.f, float(size.Width) / Canvas.Width) : 1.f;
        const float y = original ? std::max(1.f, float(size.Height) / Canvas.Height) : 1.f;
        const std::array horizontal = { x, 0.f, 1.f, 0.f };
        const std::array vertical = { 0.f, y, 1.f, 0.f };
        const std::array fade = { 0.f, y, 0.6f, 0.f };
        const std::array mix = { 0.f, y, 0.6f, 1.f };
        const std::array inputs = { glow.Color, halo.Color, history, destination ? TargetHandle{} : recorder.GetCurrentPass()->Color, emission };
        // Keep constants in declaration order. The scheduler resolves the actual draw order.
        const std::array full = { 1.f / size.Width, 1.f / size.Height, opacity, 0.f };
        const std::array reduced = { 1.f / quarter.Width, 1.f / quarter.Height, 1.f, 0.f };
        const std::array blocks = {
            Block(horizontal), Block(Down),
            Block(horizontal), Block(vertical), Block(fade), Block(mix),
            Block(full), Block(reduced), Block(Across), Block(Down), Block(full),
            Block(Across), Block(fade), Block(mix)
        };
        const auto stages = sharpShader ? blocks.size() : blocks.size() - SharpPasses;
        const auto parameters = std::span(blocks).first(scaleShader ? stages : ReflectionPasses);
        return graph.Record(surface, { output, vertex, inputs, parameters, destination, size, blend });
    }

    Extent SceneGlow::Resolve(FrameSurface& surface, bool cut)
    {
        if (!sceneDepth)
            return surface.Begin();
        sceneDepth = {};
        if (!history)
            history = recorder.CreateTarget({ emission ? size : quarter, colorFormat });
        if (!history)
            return surface.Begin();
        BlendState blend;
        blend.Enable = !fresh && !cut;
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        const auto output = emission ? Sharp : Narrow;
        const auto withHalo = emission ? SharpWide : Wide;
        resolved = Filter(surface, wide ? withHalo : output, history, blend);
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
        if (!Filter(surface, Add, {}, blend) || !(blurAmount > 0.f))
            return;
        // USA 0x1772E0 reduces the combined scene and blends the filtered colour back over it.
        blend.SourceColor = BlendFactor::SourceAlpha;
        blend.DestinationColor = BlendFactor::InverseSourceAlpha;
        // Sharp can reach this pass without a reflection lending its quarter-size colour.
        if (!glow.Color)
            glow.Color = recorder.CreateTarget({ quarter, colorFormat });
        Filter(surface, CompositeScene, {}, blend, std::min(1.f, blurAmount));
    }
}
