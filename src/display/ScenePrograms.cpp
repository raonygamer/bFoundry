#include <foundry/display/ScenePrograms.hpp>

#include <foundry/Logger.hpp>
#include <foundry/display/GroundCover.hpp>
#include <foundry/display/Skinning.hpp>
#include <foundry/display/Surface.hpp>
#include <foundry/graphics/Shader.hpp>

#include <type_traits>

namespace foundry::display
{
    namespace render = host::render;

    ScenePrograms::ScenePrograms(host::render::Renderer& renderer, const runner::package::Path& shaders, graphics::MeshPrograms& meshes) :
        Meshes(meshes),
        recorder(renderer)
    {
        const auto load = [&](render::ShaderStage stage, const char* file)
        {
            const auto module = graphics::LoadShader(recorder, stage, shaders / file);
            if (module)
                modules.push_back(module);
            else
                Logger::Warn("graphics: unavailable shader {}", file);
            return module;
        };
        const auto vertex = [&](const char* file)
        {
            return load(render::ShaderStage::Vertex, file);
        };
        const auto fragment = [&](const char* file)
        {
            return load(render::ShaderStage::Fragment, file);
        };
        const auto setup = [](render::DrawCall& draw, render::ShaderHandle vs, render::ShaderHandle fs)
        {
            auto& pipeline = draw.Pipeline;
            pipeline.VertexShader = vs;
            pipeline.FragmentShader = fs;
            pipeline.DepthFormat = render::Format::Depth24Stencil8;
            pipeline.PrimitiveTopology = render::Topology::TriangleStrip;
            draw.State.DepthTest = true;
            draw.State.DepthWrite = true;
        };
        setup(WeaponDraw, vertex("Skin.vert.spv"), fragment("Reflect.frag.spv"));
        setup(Reflective, vertex("Reflect.vert.spv"), WeaponDraw.Pipeline.FragmentShader);
        setup(Water, vertex("Water.vert.spv"), fragment("Water.frag.spv"));
        setup(Gloss, vertex("Gloss.vert.spv"), fragment("Gloss.frag.spv"));
        setup(Meshes.World, vertex("World.vert.spv"), fragment("World.frag.spv"));
        setup(Meshes.Color, vertex("Color.vert.spv"), fragment("Color.frag.spv"));
        setup(Volume, vertex("LightVolume.vert.spv"), fragment("LightVolume.frag.spv"));
        setup(Meshes.Surface, vertex("Surface.vert.spv"), fragment("Surface.frag.spv"));
        setup(Meshes.Character, vertex("Character.vert.spv"), Meshes.Color.Pipeline.FragmentShader);
        if (recorder.GetCapabilities().Velocity)
        {
            Meshes.World.Velocity = { vertex("WorldVelocity.vert.spv"), fragment("WorldVelocity.frag.spv") };
            Gloss.Velocity = { vertex("GlossVelocity.vert.spv"), fragment("GlossVelocity.frag.spv") };
            Meshes.Color.Velocity = { vertex("ColorVelocity.vert.spv"), fragment("ColorVelocity.frag.spv") };
            Meshes.Surface.Velocity = { vertex("SurfaceVelocity.vert.spv"), fragment("SurfaceVelocity.frag.spv") };
            WeaponDraw.Velocity = { vertex("SkinVelocity.vert.spv"), fragment("ReflectVelocity.frag.spv") };
            Reflective.Velocity = { vertex("ReflectVelocity.vert.spv"), WeaponDraw.Velocity.Fragment };
            Meshes.Character.Velocity = { vertex("CharacterVelocity.vert.spv"), Meshes.Color.Velocity.Fragment };
        }
        setup(Ground, vertex("GroundCover.vert.spv"), fragment("GroundCover.frag.spv"));
        setup(Glass, vertex("Glass.vert.spv"), fragment("Glass.frag.spv"));
        setup(Tracers, vertex("Tracer.vert.spv"), fragment("Tracer.frag.spv"));
        setup(Muzzle, vertex("Muzzle.vert.spv"), Tracers.Pipeline.FragmentShader);
        setup(Decals, vertex("Decal.vert.spv"), fragment("Decal.frag.spv"));
        setup(Shadows, vertex("Shadow.vert.spv"), fragment("Shadow.frag.spv"));
        setup(Sky, vertex("Sky.vert.spv"), fragment("Sky.frag.spv"));
        TintShader = fragment("Tint.frag.spv");
        setup(Particles, vertex("Particle.vert.spv"), fragment("Particle.frag.spv"));
        setup(Sparks, vertex("Sparks.vert.spv"), fragment("Sparks.frag.spv"));
        if (recorder.GetCapabilities().Velocity)
        {
            Ground.Velocity.Fragment = fragment("GroundCoverVelocity.frag.spv");
            Water.Velocity.Fragment = fragment("WaterVelocity.frag.spv");
            Glass.Velocity.Fragment = fragment("GlassVelocity.frag.spv");
            Tracers.Velocity.Fragment = fragment("TracerVelocity.frag.spv");
            Muzzle.Velocity.Fragment = Tracers.Velocity.Fragment;
            Particles.Velocity.Fragment = fragment("ParticleVelocity.frag.spv");
            Sparks.Velocity.Fragment = fragment("SparksVelocity.frag.spv");
        }
        Sparks.Pipeline.PrimitiveTopology = render::Topology::Triangles;
        // USA 0x16DD00 uses source alpha additive blending and keeps the scene depth.
        SetSurfaceState(Sparks, 0x15);
        GroundCover::SetLayout(Ground.Pipeline);
        // USA 0x17705D enables depth writes, disables culling and selects source alpha blending.
        SetSurfaceState(Ground, 0x12);
        SetSkinLayout(WeaponDraw.Pipeline);
        SetSkinLayout(Meshes.Character.Pipeline);
        auto& layout = Meshes.World.Pipeline;
        auto& volume = Volume.Pipeline;
        using black::LightVolumeVertex;
        volume.BindingCount = 1;
        volume.Bindings[0].Stride = sizeof(LightVolumeVertex);
        volume.AttributeCount = 3;
        volume.Attributes[0] = { 0, 0, { render::VertexComponent::Float32, 3 }, offsetof(LightVolumeVertex, Position) };
        volume.Attributes[1] = { 1, 0, { render::VertexComponent::UInt32, 1 }, offsetof(LightVolumeVertex, Normal) };
        volume.Attributes[2] = { 2, 0, { render::VertexComponent::UNorm8BGRA, 4 }, offsetof(LightVolumeVertex, Tint) };
        static_assert(std::is_layout_compatible_v<black::WorldVertex, graphics::LightmapVertex>);
        static_assert(std::is_layout_compatible_v<black::SurfaceVertex, graphics::ColorVertex>);
        static_assert(std::is_layout_compatible_v<black::SurfaceVertex, graphics::LitVertex>);
        static_assert(std::is_layout_compatible_v<black::SkinVertex, graphics::SkinVertex>);
        using graphics::LightmapVertex;
        using render::VertexComponent;
        layout.BindingCount = 1;
        layout.Bindings[0].Stride = sizeof(LightmapVertex);
        layout.AttributeCount = 3;
        layout.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(LightmapVertex, Position) };
        layout.Attributes[1] = { 1, 0, { VertexComponent::Float32, 2 }, offsetof(LightmapVertex, UV) };
        layout.Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(LightmapVertex, LightUV) };
        using black::GlossVertex;
        auto& gloss = Gloss.Pipeline;
        gloss.BindingCount = 1;
        gloss.Bindings[0].Stride = sizeof(GlossVertex);
        gloss.AttributeCount = 3;
        gloss.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(GlossVertex, Position) };
        gloss.Attributes[1] = { 1, 0, { VertexComponent::Float32, 2 }, offsetof(GlossVertex, UV) };
        gloss.Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(GlossVertex, LightUV) };
        using black::SurfaceVertex;
        for (auto* pipeline : { &Meshes.Color.Pipeline, &Meshes.Surface.Pipeline, &Reflective.Pipeline })
        {
            const bool tint = pipeline == &Meshes.Color.Pipeline;
            pipeline->BindingCount = 1;
            pipeline->Bindings[0].Stride = sizeof(SurfaceVertex);
            pipeline->AttributeCount = 3;
            pipeline->Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(SurfaceVertex, Position) };
            pipeline->Attributes[1] = { 1, 0, tint ? render::VertexFormat{ VertexComponent::UNorm8BGRA, 4 } : render::VertexFormat{ VertexComponent::UInt32, 1 }, offsetof(SurfaceVertex, Attribute) };
            pipeline->Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(SurfaceVertex, UV) };
        }
        auto& water = Water;
        water.Pipeline.BindingCount = 1;
        water.Pipeline.Bindings[0].Stride = sizeof(SurfaceVertex);
        water.Pipeline.AttributeCount = 2;
        water.Pipeline.Attributes[0] = Meshes.Color.Pipeline.Attributes[0];
        water.Pipeline.Attributes[1] = Meshes.Color.Pipeline.Attributes[2];
        water.Textures[0].Sampler.U = water.Textures[0].Sampler.V = render::AddressMode::ClampToEdge;
        water.State.Cull = render::CullMode::None;
    }

    ScenePrograms::~ScenePrograms()
    {
        for (auto module : modules)
            recorder.DestroyShader(module);
    }
}
