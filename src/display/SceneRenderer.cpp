#include <foundry/display/SceneRenderer.hpp>

#include <foundry/GAllocation.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/black/Sky.hpp>
#include <foundry/black/Streaming.hpp>
#include <foundry/black/Water.hpp>
#include <foundry/display/CameraFilter.hpp>
#include <foundry/display/CasingBatch.hpp>
#include <foundry/display/ContactShadows.hpp>
#include <foundry/display/DecalBatch.hpp>
#include <foundry/display/GlassBatch.hpp>
#include <foundry/display/GroundCover.hpp>
#include <foundry/display/InterfaceBatch.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/MuzzleSprite.hpp>
#include <foundry/display/ParticleBatch.hpp>
#include <foundry/display/SceneGlow.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>
#include <foundry/display/SkyDome.hpp>
#include <foundry/display/SparkTrails.hpp>
#include <foundry/display/Surface.hpp>
#include <foundry/display/TintFilter.hpp>
#include <foundry/display/TracerBatch.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/support/ContentHash.hpp>
#include <foundry/host/support/MemoryWatch.hpp>

#include <foundry/graphics/Shader.hpp>

#include <algorithm>
#include <limits>
#include <unordered_map>

namespace foundry::display
{
    /// Title resources borrowed synchronously during display list submission.
    namespace
    {
        using host::support::MemoryWatch;
        namespace render = host::render;

        /// @param address Guest address of the resource.
        /// @param bytes Number of bytes to consume.
        /// @return Whether the entire nonempty range is in contiguous memory.
        bool Physical(bjit::guest::Address address, std::size_t bytes) noexcept
        {
            return bytes && address >= MemoryWatch::PhysicalWindow && std::uint64_t(address) + bytes <= MemoryWatch::PhysicalWindow + MemoryWatch::PhysicalSize;
        }

        /// One persistent geometry binding with write tracking and a content fallback.
        struct Stream
        {
            render::BufferHandle Buffer;   ///< Device copy.
            MemoryWatch::RangeState Range; ///< Last observation of the source.
            std::size_t Size = 0;          ///< Allocated bytes.
            std::uint64_t Hash = 0;        ///< Fingerprint of the last upload.

            /// @param recorder Device owning the buffer.
            /// @param watch Shared observation of writes in the physical window.
            /// @param address First byte of a validated range.
            /// @param bytes Size of the source in bytes.
            /// @return True when the contents changed.
            bool Sync(render::Renderer& recorder, MemoryWatch& watch, bjit::guest::Address address, std::size_t bytes)
            {
                if (!watch.IsChanged(address, bytes, Range) && Buffer)
                    return false;
                const auto* data = bjit::guest::ToPointer<const std::byte>(address);
                const auto hash = host::support::HashContents(data, bytes);
                if (Buffer && Size == bytes && Hash == hash)
                    return false;
                if (!Buffer || Size != bytes)
                {
                    recorder.DestroyBuffer(Buffer);
                    Buffer = recorder.CreateBuffer(bytes);
                    Size = bytes;
                }
                recorder.UpdateBuffer(Buffer, 0, { data, bytes });
                Hash = hash;
                return true;
            }
        };

        /// The index extrema determine the exact slice of vertex data a strip needs.
        struct Geometry
        {
            std::uint64_t Frame = 0;            ///< Most recent use by either view.
            std::unique_ptr<GroundCover> Cover; ///< Placement data for a ground-cover strip.
            Stream Indices;                     ///< Original 16-bit elements.
            Stream Vertices;                    ///< Original packed vertices without the unused prefix.
            std::uint16_t First = 0;            ///< Smallest referenced vertex.
            std::uint16_t Last = 0;             ///< Largest referenced vertex.

            /// @param recorder Device owning the geometry.
            /// @param watch Physical write tracker.
            /// @param mesh Source stream.
            /// @param strip Indexed triangle strip.
            /// @return Whether both bindings are ready to draw.
            bool Bind(render::Renderer& recorder, MemoryWatch& watch, const black::DrawMesh& mesh, const black::DrawStrip& strip)
            {
                const auto indices = strip.Indices.GetAddress();
                const auto bytes = strip.Count * sizeof(std::uint16_t);
                if (strip.Primitive != 6 || strip.Count < 3 || indices % 2 || !Physical(indices, bytes))
                    return false;
                if (Indices.Sync(recorder, watch, indices, bytes))
                {
                    const auto bounds = std::ranges::minmax(std::span(strip.Indices.Get(), strip.Count));
                    First = bounds.min;
                    Last = bounds.max;
                }
                const auto offset = std::uint64_t(mesh.VertexOffset) + First * mesh.Stride;
                const auto length = (Last - First + 1u) * mesh.Stride;
                if (offset + length > MemoryWatch::PhysicalSize)
                    return false;
                Vertices.Sync(recorder, watch, MemoryWatch::PhysicalWindow + static_cast<std::uint32_t>(offset), length);
                return Indices.Buffer && Vertices.Buffer;
            }
        };

        /// Several meshes can use one skeleton and the same inverse binds.
        struct PoseKey
        {
            bjit::guest::Address Remap;     ///< Ordered joint indices.
            bjit::guest::Address Bind;      ///< Inverse bind matrices.
            bjit::guest::Address Transform; ///< Parent transform.
            std::size_t Count;              ///< Palette size.
            /// @return Whether both meshes share the same pose inputs.
            bool operator==(const PoseKey&) const = default;
        };

        /// Retain the instance across consecutive frames of the same animation.
        struct Actor
        {
            PoseKey Key = {};                  ///< Stable across alternating animation buffers.
            bjit::guest::Address Skeleton = 0; ///< Current frame's animation buffer.
            graphics::Instance Object;         ///< Scene handle for all meshes sharing this pose.
        };

        /// One rigid transform reused by every strip sharing the title's matrix.
        struct Rigid
        {
            graphics::Instance Object; ///< Scene handle for this transform.
            std::uint64_t Frame = 0;   ///< Most recent use by the main camera.
        };

        /// Persistent data specific to one display list and its provider.
        struct Layer
        {
            std::unordered_map<bjit::guest::Address, Rigid> Transforms;          ///< Transform handles local to this provider.
            Identifier ID;                                                       ///< Camera subscription.
            std::uint64_t LastFrame = std::numeric_limits<std::uint64_t>::max(); ///< Last accepted submission.
            std::vector<black::DrawOrder> Order;                                 ///< Cached order for sorted lists.
            std::vector<Actor> Actors;                                           ///< One entry per distinct animated pose.
            bool Reported = false;                                               ///< First successful submission logged.
            bool Failed = false;                                                 ///< Scene failure already logged.

            /// @param id Stable identity shared with mods.
            explicit Layer(Identifier id) :
                ID(id)
            {
            }

            /// Reuse the sorted indices while all keys still refer to the same entries.
            /// @param list Sorted title list using USA 0x156D80 or 0x156DA0.
            void Sort(const black::DrawList& list)
            {
                if (!list.Order || !list.Count)
                {
                    Order.clear();
                    return;
                }
                const std::span keys(list.Order.Get(), list.Count);
                if (Order.size() == keys.size() && std::ranges::all_of(Order, [&](const auto& sorted)
                {
                    if (sorted.Index < 0 || static_cast<std::size_t>(sorted.Index) >= keys.size())
                        return false;
                    const auto& key = keys[static_cast<std::size_t>(sorted.Index)];
                    return key.Index == sorted.Index && key.Key == sorted.Key && key.Kind == sorted.Kind && (ID != graphics::Translucent || key.Depth == sorted.Depth);
                }))
                    return;
                Order.assign(keys.begin(), keys.end());
                std::ranges::sort(Order, [depth = ID == graphics::Translucent](const auto& a, const auto& b)
                {
                    if (a.Kind != b.Kind)
                        return a.Kind < b.Kind;
                    if (a.Key != b.Key)
                        return a.Key < b.Key;
                    return depth && a.Depth > b.Depth;
                });
            }
        };

        /// Shared material block for World.vert and World.frag.
        struct WorldParameters
        {
            graphics::LinearFog Fog; ///< Camera atmosphere.
            float Scroll;            ///< Signed offset of the detail image.
        };

        static_assert(offsetof(WorldParameters, Scroll) == 32 && sizeof(WorldParameters) == 36);

        /// Fragment blocks shared with Color.frag and Surface.frag.
        struct ColorParameters
        {
            graphics::LinearFog Fog; ///< Current view atmosphere.
            float Cutoff;            ///< Alpha rejection threshold.
        };

        /// Per-view and per-material parameters in the lit fragment shader.
        struct LitParameters
        {
            graphics::LinearFog Fog;  ///< Current view atmosphere.
            SurfaceLighting Lighting; ///< Irradiance and tint of this object.
        };

        /// Fog in the fragment stage followed by the vertex block in Reflection.glsl.
        struct ReflectionParameters
        {
            graphics::LinearFog Fog;                   ///< Camera atmosphere.
            SurfaceLighting Lighting;                  ///< Diffuse material and irradiance in the shader normal basis.
            std::array<float, 4> Eye;                  ///< World-space eye padded to one vector.
            std::array<std::array<float, 4>, 3> Basis; ///< Padded columns of the reflection frame.
        };

        static_assert(offsetof(ReflectionParameters, Lighting) == 32 && offsetof(ReflectionParameters, Eye) == 96);
        static_assert(offsetof(ReflectionParameters, Basis) == 112 && sizeof(ReflectionParameters) == 160);

        /// Shared material binding in both stages of the light volume program.
        struct VolumeParameters
        {
            VolumeLighting Lighting; ///< Per-strip colours, local eye and distance scale.
            float Cutoff;            ///< Alpha rejection threshold in the fragment stage.
        };

        static_assert(offsetof(VolumeParameters, Cutoff) == 48);
        static_assert(offsetof(ColorParameters, Cutoff) == 32 && offsetof(LitParameters, Lighting) == 32);

        /// A prepared draw with no borrowed references to the scene provider.
        struct Submission
        {
            render::DrawCall& Draw;            ///< Stable draw template for this layout.
            const black::DrawEntry& Entry;     ///< Borrowed through synchronous recording.
            render::TextureBinding Base;       ///< Base image for this mesh.
            graphics::Instance Object;         ///< Rigid or animated object to draw.
            render::TextureBinding Light = {}; ///< Optional light map.
        };
    }

    /// State owned by the title producer. Its lifetime is bounded by the renderer and guest machine.
    struct SceneRenderer::State
    {
        render::Renderer& Recorder;                                                     ///< Device resource owner.
        graphics::Composition& Composition;                                             ///< Shared producer registrations.
        MemoryWatch Watch;                                                              ///< Guest write generations shared across strips.
        MaterialImages Images;                                                          ///< Resident title textures.
        InterfaceBatch Interface;                                                       ///< Title HUD, captions and menu layers.
        graphics::LinearFog Fog;                                                        ///< Last atmosphere selected for this scene.
        render::DrawCall Water;                                                         ///< Projected reflection and optional caustics.
        render::TargetHandle Reflected;                                                 ///< Reduced colour borrowed until water submission.
        const black::Water* PlaneMeshes = nullptr;                                      ///< Borrowed during the water view.
        bool WaterReported = false;                                                     ///< Logged first submission.
        bool WaterFailed = false;                                                       ///< Logged first unavailable view.
        SkyDome Dome;                                                                   ///< Indexed sectors shared across views.
        render::DrawCall Sky;                                                           ///< Procedural sky pipeline.
        bool SkyReported = false;                                                       ///< Logged the first sky submission.
        bool SkyFailed = false;                                                         ///< Logged an unavailable sky view.
        GAllocation Sphere;                                                             ///< Aligned title storage reused across synchronous receiver queries.
        ContactShadows Receivers;                                                       ///< Contact geometry collected before entering the recorder.
        render::DrawCall Shadows;                                                       ///< Shared contact projection pipeline.
        bool ShadowsReported = false;                                                   ///< First nonempty batch logged.
        bool ShadowsFailed = false;                                                     ///< First unavailable shadow pass logged.
        DecalBatch Impacts;                                                             ///< Resident impact records and current prop transforms.
        render::DrawCall Decals;                                                        ///< Atlas and packaged impact shaders.
        bool DecalsReported = false;                                                    ///< First nonempty batch logged.
        bool DecalsFailed = false;                                                      ///< First unavailable pass logged.
        GlassBatch Windows;                                                             ///< Streamed panes and moving shards.
        render::DrawCall Glass;                                                         ///< Shared glass shaders.
        const black::Glass* Panes = nullptr;                                            ///< Borrowed only while composing glass.
        bool GlassReported = false;                                                     ///< Logged the first nonempty view.
        bool GlassFailed = false;                                                       ///< Logged the first unavailable view.
        render::DrawCall Muzzle;                                                        ///< Flash projection with the shared sprite fragment program.
        const black::MuzzleFlash* Flash = nullptr;                                      ///< Borrowed during the muzzle view.
        bool FlashFailed = false;                                                       ///< Logged an unavailable view.
        TracerBatch Beams;                                                              ///< Projectile endpoints retained across simulation steps.
        render::DrawCall Tracers;                                                       ///< Sprites and beam shaders.
        const black::Tracers* Shots = nullptr;                                          ///< Borrowed during synchronous tracer recording.
        bool TracersReported = false;                                                   ///< Logged the first group of beams.
        bool TracersFailed = false;                                                     ///< Logged the first unavailable view.
        render::ShaderHandle TintShader;                                                ///< Full-screen colour filter.
        render::FrameSurface* Picture = nullptr;                                        ///< Active picture during the filter callbacks.
        const black::ScreenTint* Tint = nullptr;                                        ///< Scene colours borrowed during recording.
        bool TintFailed = false;                                                        ///< Logged first unavailable pass.
        CameraFilter Blur;                                                              ///< Camera-dependent two-pass filter.
        SceneGlow Glow;                                                                 ///< Persistent reduced targets and colour history.
        bool Deferred = false;                                                          ///< Previous frame drew the weapon after blur.
        bool GlowFailed = false;                                                        ///< Logged an unavailable effect.
        ParticleBatch Sprites;                                                          ///< Instanced scene and secondary view particles.
        render::DrawCall Particles;                                                     ///< Shared billboard shaders.
        bool ParticlesReported = false;                                                 ///< Logged first nonempty batch.
        bool ParticlesFailed = false;                                                   ///< Logged first unavailable pass.
        SparkTrails Trails;                                                             ///< Simulation history and persistent ribbon indices.
        render::DrawCall Sparks;                                                        ///< Additive trail pipeline.
        graphics::Projection SparkProjection;                                           ///< Eye-space projection captured before callbacks.
        std::span<const black::SparkEmitter> Emitters;                                  ///< Borrowed during the spark pass.
        bool SparksReported = false;                                                    ///< Logged first nonempty batch.
        bool SparksFailed = false;                                                      ///< Logged first unavailable pass.
        render::DrawCall Ground;                                                        ///< Ground-cover pipeline.
        const black::GrassField* Field = nullptr;                                       ///< Borrowed only during a ground-cover pass.
        bool GroundReported = false;                                                    ///< First successful batch logged.
        bool GroundFailed = false;                                                      ///< First unavailable pass logged.
        GPointer<const black::DrawTexture> ReflectionMap;                               ///< Arena-owned map selected at weapon effect initialization.
        std::array<std::array<float, 4>, 3> ReflectionBasis;                            ///< Unmirrored camera axes for rigid reflections.
        render::DrawCall Reflective;                                                    ///< Rigid surface with the weapon reflection map.
        render::DrawCall WeaponDraw;                                                    ///< First-person skin.
        render::DrawCall Character;                                                     ///< Animated lit mesh.
        render::DrawCall Color;                                                         ///< Rigid vertex-coloured mesh.
        render::DrawCall Volume;                                                        ///< Untextured light volume.
        std::array<float, 3> Eye = {};                                                  ///< World-space camera captured with the active draw list.
        render::DrawCall Surface;                                                       ///< Rigid lit mesh.
        std::array<graphics::Affine, std::numeric_limits<std::int8_t>::max()> Matrices; ///< Reused scratch space for one signed-byte joint count.
        render::DrawCall Gloss;                                                         ///< Lightmapped geometry with a projected highlight.
        render::DrawCall World;                                                         ///< Pipeline for lightmapped world geometry.
        std::unordered_map<bjit::guest::Address, Geometry> Strips;                      ///< Geometry keyed by the strip record across resorting.
        /// BLACK's seven lists in initialization order. The main glow pass consumes list three
        /// separately at quarter resolution. USA 0x1791A7 and 0x1792A5 draw the secondary pair.
        std::array<Layer, 7> Lists = { Layer(graphics::World), Layer(graphics::Characters), Layer(graphics::Translucent),
                                       Layer(graphics::SecondaryLightVolumes), Layer(graphics::SecondaryEmissions), Layer(graphics::Viewmodel), Layer(graphics::LateWorld) };
        Layer* Active = nullptr;                                           ///< Current list during synchronous producer callbacks, null for procedural views.
        Layer Volumes = Layer(graphics::LightVolumes);                     ///< Additive meshes sharing scene depth.
        Layer Cartridges = Layer(graphics::Casings);                       ///< Live and settled cases.
        std::vector<CasingDraw> Cases;                                     ///< Pool references and world poses in material order.
        std::uint64_t Cleaned = std::numeric_limits<std::uint64_t>::max(); ///< Last resource collection.
        std::vector<Submission> Pending;                                   ///< Visible meshes and instance handles.
        std::span<const black::DrawEntry> Entries;                         ///< Borrowed only during synchronous recording.
        bool Local = false;                                                ///< Whether the common transform is folded into the camera.
        hooks::OwnedHookGroup Hooks;                                       ///< List interception for this session.

        /// @param session Session supplying the recorder and title memory.
        /// @param composition Shared scene.
        State(host::Context& session, graphics::Composition& composition) :
            Recorder(*session.Renderer),
            Composition(composition),
            Images(Recorder, Watch),
            Interface(Recorder, Images),
            Dome(Recorder),
            Impacts(Recorder),
            Windows(Recorder, Watch),
            Beams(Recorder),
            Blur(Recorder),
            Glow(Recorder),
            Sprites(Recorder),
            Trails(Recorder),
            Hooks(*session.Runner.Machine)
        {
            if (session.Options.WriteTracking)
                Watch.Attach(*session.Runner.Machine);
        }

        /// @param device Frame recorder synchronized with presentation.
        /// @return Whether the environment and transient layers are bound.
        bool BindTint(host::d3d::Direct3D& device)
        {
            if (!black::ScreenTint::Draw || !black::FogSettings::Current)
                return false;
            return Hooks.HookFunction(black::ScreenTint::Draw, [this, &device](auto&, GPointer<black::ScreenTint> tint)
            {
                const auto* environment = black::FogSettings::Get();
                const auto* display = black::Display::Get();
                if (!environment || !tint || !display)
                    return;
                TintFilter::Update(*tint, environment->Tint);
                device.RecordFrame([&](auto& surface)
                {
                    const auto size = surface.Begin();
                    if (!size.Width || !size.Height)
                        return;
                    Picture = &surface;
                    Tint = tint.Get();
                    const auto result = Composition.Render(SceneView(*display, graphics::ScreenTint.Value, size));
                    Tint = nullptr;
                    Picture = nullptr;
                    if (!result && !TintFailed)
                    {
                        Logger::Warn("graphics: tint pass unavailable ({})", static_cast<unsigned>(result.error()));
                        TintFailed = true;
                    }
                });
            });
        }

        /// @param display Current camera.
        /// @param id Registered particle or effect view.
        /// @param size Active attachment dimensions.
        /// @param failed Suppress repeated logging for this stage.
        void EffectView(const black::Display& display, Identifier id, render::Extent size, bool& failed)
        {
            auto view = SceneView(display, id.Value, size);
            view.Fog = Fog;
            const auto result = Composition.Render(view);
            if (!result && !failed)
            {
                Logger::Warn("graphics: effect view {} unavailable ({})", id.Value, static_cast<unsigned>(result.error()));
                failed = true;
            }
        }

        /// @param display Camera already reflected by BLACK.
        /// @param surface Admitted picture whose scene attachments must survive this pass.
        /// @param water Visible water surface and lighting.
        void Reflect(const black::Display& display, render::FrameSurface& surface, const black::Water& water)
        {
            Reflected = {};
            const auto size = Glow.BeginReflection(surface);
            if (!size.Width)
                return;
            std::array<float, 3> tint;
            std::ranges::transform(water.Tint, tint.begin(), [](auto channel)
            {
                return channel / 255.f;
            });
            Dome.Prepare(tint);
            if (black::Sky::Planar && black::Sky::Gradient && black::Sky::Clouds && black::Sky::Overcast)
            {
                SelectSky(tint);
                EffectView(display, graphics::ReflectedSky, size, SkyFailed);
            }
            const auto frame = surface.GetPictureIndex();
            Render(frame, size, display, display.SceneLists[3], Lists[3]);
            Render(frame, size, display, display.SceneLists[4], Lists[4]);
            EffectView(display, graphics::SecondaryParticles, size, ParticlesFailed);
            Reflected = Glow.ResolveReflection(surface);
        }

        /// @param tint Camera-specific sky modulation.
        void SelectSky(const std::array<float, 3>& tint)
        {
            const bool planar = *black::Sky::Planar != 0;
            Dome.Select(tint, planar);
            Sky.Textures[0] = Images.Bind(*black::Sky::Gradient, 0);
            Sky.Textures[1] = Images.Bind(planar ? *black::Sky::Overcast : *black::Sky::Clouds);
        }

        /// Install both drawing regions as a unit. BLACK retains the mirror transform, camera restore,
        /// animation clock and environment update between them.
        /// @param session Host providing the executable and recorder.
        void BindWater(host::Context& session)
        {
            constexpr game::CodeSite Reflection = { 0x0017903F, "8B FB E8 ? ? ? ? 85 DB 74 21 8D 4B 28 51 8D 53 10 52" };
            constexpr game::CodeSite Restore = { 0x0017941F, "A1 ? ? ? ? 8B 3D ? ? ? ? 05 40 07 00 00 81 C7 50 D4 00 00" };
            constexpr game::CodeSite Plane = { 0x00177848, "A1 ? ? ? ? 33 DB 3B C3 A1 ? ? ? ? BF 01 00 00 00" };
            constexpr game::CodeSite Done = { 0x00177BE0, "5F 5E 5B 8B E5 5D C2 04 00" };
            constexpr std::array Sites = { Reflection, Restore, Plane, Done };
            if (!game::Present(game::CodeSearch(*session.Runner.Machine), "water rendering", Sites))
                return;

            using bjit::guest::Register;
            Hooks.HookInstruction(Reflection.Address, [this, device = session.Direct3D, resume = Restore.Address](bjit::hook::InstructionContext& context)
            {
                const auto* display = black::Display::Get();
                const auto* water = bjit::guest::ToPointer<const black::Water>(context.GetRegister(Register::ESI));
                if (display && water)
                {
                    device->RecordFrame([&](auto& surface)
                    {
                        Reflect(*display, surface, *water);
                    });
                }
                if (black::ParticleQueues::Current)
                    ParticleBatch::Consume(*black::ParticleQueues::Current, true);
                context.ContinueAt(resume);
            });
            Hooks.HookInstruction(Plane.Address, [this, device = session.Direct3D, resume = Done.Address](bjit::hook::InstructionContext& context)
            {
                const auto* display = black::Display::Get();
                const auto* water = bjit::guest::ToPointer<const black::Water>(context.GetRegister(Register::ESI));
                if (display && water)
                {
                    // USA 0x17783C saves the selected texture before the fog call pops its argument.
                    struct PlaneStack
                    {
                        Padding<0x18> Unknown0;                   ///< Registers and scratch before the current animation frame.
                        GPointer<const black::DrawTexture> Image; ///< Caustic layer or null.
                    };
                    const auto image = bjit::guest::ToPointer<const PlaneStack>(context.GetRegister(Register::ESP))->Image;
                    device->RecordFrame([&](auto& surface)
                    {
                        const auto size = surface.Begin();
                        if (!size.Width)
                            return;
                        PlaneMeshes = water;
                        Water.Textures[0].Target = Reflected;
                        Water.Textures[1] = Images.Bind(image);
                        EffectView(*display, graphics::Water, size, WaterFailed);
                        PlaneMeshes = nullptr;
                        Reflected = {};
                    });
                }
                context.ContinueAt(resume);
            });
        }

        /// @param view Restored scene camera, after the reflected view has finished.
        void RecordWater(const graphics::View& view)
        {
            if (!PlaneMeshes || PlaneMeshes->Count <= 0 || static_cast<std::size_t>(PlaneMeshes->Count) > PlaneMeshes->Meshes.size() ||
                !Water.Pipeline.VertexShader || !Water.Pipeline.FragmentShader || !Water.Textures[0].Target)
                return;

            struct Parameters
            {
                graphics::LinearFog Fog;    ///< Main view fog.
                std::array<float, 2> Pixel; ///< Reciprocal main extent.
                std::uint32_t Animated;     ///< A caustic image was selected.
            };

            const Parameters parameters = { view.Fog, { 1.f / view.Size.Width, 1.f / view.Size.Height }, bool(Water.Textures[1].Texture) };
            auto call = Water;
            call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
            call.VertexUniforms = { std::as_bytes(std::span(&view.Clip, 1)) };
            call.FragmentUniforms = { std::as_bytes(std::span(&parameters, 1)) };
            std::size_t submitted = 0;
            for (const auto mesh : std::span(PlaneMeshes->Meshes).first(PlaneMeshes->Count))
            {
                if (!mesh || mesh->Stride != sizeof(black::SurfaceVertex) || mesh->Count <= 0 || !Physical(mesh->Strips.GetAddress(), sizeof(black::DrawStrip) * mesh->Count))
                    continue;
                for (std::int32_t i = 0; i < mesh->Count; ++i)
                {
                    const auto& strip = mesh->Strips.Get()[i];
                    auto& geometry = Strips[mesh->Strips.GetAddress() + i * sizeof(strip)];
                    geometry.Frame = Recorder.GetFrameIndex();
                    if (!geometry.Bind(Recorder, Watch, *mesh, strip))
                        continue;
                    call.VertexBuffers[0].Buffer = geometry.Vertices.Buffer;
                    const render::IndexedDraw range = { strip.Count, 1, 0, -static_cast<std::int32_t>(geometry.First) };
                    Recorder.Draw(call, { geometry.Indices.Buffer, std::span(&range, 1) });
                    ++submitted;
                }
            }
            if (submitted && !WaterReported)
            {
                Logger::Info("graphics: {} water strips submitted, animated = {}", submitted, parameters.Animated);
                WaterReported = true;
            }
        }

        /// @param surface Admitted picture.
        /// @param display Scene camera.
        /// @param effects Simulation state for this picture.
        /// @param producer Main producer, excluded when checking for optional mod submissions.
        void Emissions(render::FrameSurface& surface, const black::Display& display, const black::SceneEffects& effects, const graphics::Producer& producer)
        {
            const auto& queues = *black::ParticleQueues::Current;
            const auto quarter = Glow.Begin(surface);
            const bool reduced = quarter.Width != 0;
            if (!reduced && !GlowFailed)
            {
                Logger::Warn("graphics: glow unavailable, drawing emissions at scene resolution");
                GlowFailed = true;
            }
            const auto extent = reduced ? quarter : surface.Begin();
            const auto frame = surface.GetPictureIndex();
            const bool cut = Deferred != effects.IsViewmodelDeferred() || frame != Volumes.LastFrame + 1;
            Deferred = effects.IsViewmodelDeferred();
            Render(frame, extent, display, display.SceneLists[3], Volumes);
            EffectView(display, graphics::ParticleGlow, extent, ParticlesFailed);
            if (queues.Counts[2] > 0 || Composition.HasOtherProducer(graphics::ParticleHalo, producer))
            {
                const auto halo = reduced ? Glow.BeginHalo() : extent;
                EffectView(display, graphics::ParticleHalo, halo.Width ? halo : extent, ParticlesFailed);
            }
            const auto full = reduced ? Glow.Resolve(surface, cut) : extent;
            EffectView(display, graphics::Particles, full, ParticlesFailed);
            if (reduced)
            {
                // USA 0x1772EC excludes normal rendering and mode four from the full-scene blur.
                const bool blur = effects.ScreenEffect != 0 && effects.ScreenEffect != 4;
                Glow.Composite(surface, blur ? effects.Blend : 0.f);
            }
        }

        /// @param device Frame recorder synchronized with presentation.
        /// @param producer Registered title producer.
        /// @return Whether the main and secondary scene particle entry points were bound.
        bool BindEffects(host::d3d::Direct3D& device, const graphics::Producer& producer)
        {
            using List = black::ParticleQueues;
            if (!List::Draw || !List::Current || !List::Time || !black::SceneEffects::Draw || !black::CameraBlur::Update)
                return false;
            // The secondary camera enters the particle routine independently of the main scene.
            return Hooks.HookFunction(List::Draw, [this, &device](auto&, std::uint32_t mode)
            {
                const bool secondary = (mode & 0xFF) != 0;
                const auto* display = black::Display::Get();
                if (display && display->ParticleCamera)
                {
                    device.RecordFrame([&](auto& surface)
                    {
                        const auto size = surface.Begin();
                        if (size.Width && size.Height)
                            EffectView(*display, secondary ? graphics::SecondaryParticles : graphics::Particles, size, ParticlesFailed);
                    });
                }
                ParticleBatch::Consume(*List::Current, secondary);
            }) && Hooks.HookFunction(black::SceneEffects::Draw, [this, &device, &producer](auto&, GPointer<black::SceneEffects> effects)
            {
                const auto* display = black::Display::Get();
                if (!display || !effects)
                    return;
                device.RecordFrame([&](auto& surface)
                {
                    const auto* world = black::World::Get();
                    const auto* game = black::Game::Get();
                    if (world && game)
                    {
                        const bool frozen = game->Paused || game->Stalled || game->FreezeEffects == 1;
                        const auto* camera = frozen ? black::Camera::Get() : nullptr;
                        Trails.Sample(display->View.WorldToView, world->Timer.Time, world->Timer.Delta, frozen, camera && camera->ResetTrails);
                    }
                    const auto size = surface.Begin();
                    if (!size.Width || !size.Height)
                        return;
                    Panes = &effects->Windows;
                    EffectView(*display, graphics::Glass, size, GlassFailed);
                    Panes = nullptr;
                    SparkProjection = display->View.ViewToClip;
                    if (effects->Sparks.Emitters)
                        Emitters = { effects->Sparks.Emitters.Get(), effects->Sparks.Count };
                    EffectView(*display, graphics::Sparks, size, SparksFailed);
                    Emitters = {};
                    Shots = &effects->Streaks;
                    EffectView(*display, graphics::Tracers, size, TracersFailed);
                    Shots = nullptr;
                    Emissions(surface, *display, *effects, producer);
                });
                TracerBatch::Consume(effects->Streaks);
                ParticleBatch::Consume(*List::Current, false);
                // These independent effects run after the glow. Their camera update must also run on skipped frames.
                auto& blur = effects->Blur;
                black::CameraBlur::Update(GPointer<black::CameraBlur>::Of(&blur));
                if (blur.Intensity > CameraFilter::Threshold && display->ViewportHeight)
                {
                    const auto& viewport = display->View.Viewport;
                    const float height = static_cast<float>(display->ViewportHeight);
                    device.RecordFrame([&](auto& surface)
                    {
                        Blur.Record(surface, blur.Projection, blur.Intensity, { viewport[1] / height, viewport[3] / height });
                    });
                }
                if (effects->Quad.Flash.Stage < 3 || Composition.HasOtherProducer(graphics::MuzzleFlash, producer))
                {
                    device.RecordFrame([&](auto& surface)
                    {
                        const auto size = surface.Begin();
                        if (!size.Width || !size.Height)
                            return;
                        Flash = &effects->Quad.Flash;
                        EffectView(*display, graphics::MuzzleFlash, size, FlashFailed);
                        Flash = nullptr;
                    });
                }
            });
        }

        /// Resolve level resources without entering guest code under the recorder lock.
        /// @param device Frame recorder used to publish the selected image.
        /// @return Whether weapon effect initialization was replaced.
        bool BindWeaponEffects(host::d3d::Direct3D& device)
        {
            using black::EffectQuad;
            if (!EffectQuad::Initialize || !EffectQuad::ReflectionName || !black::Resources::FindTexture)
                return false;
            // The six vertices built at USA 0x161D00 are now generated by Muzzle.vert.
            return Hooks.HookFunction(EffectQuad::Initialize, [this, &device](auto&, GPointer<EffectQuad>)
            {
                const auto resources = black::Resources::Get();
                const auto map = resources ? black::Resources::FindTexture(resources, EffectQuad::ReflectionName.GetPointer()).As<const black::DrawTexture>() : nullptr;
                device.RecordFrame([&](auto&)
                {
                    ReflectionMap = map;
                });
                if (!map)
                    Logger::Warn("graphics: weapon reflection texture unavailable");
                return true;
            });
        }

        /// @return Whether the scene can retain projectile endpoints from creation to expiry.
        bool BindTracers()
        {
            using List = black::Tracers;
            if (!List::Initialize || !List::Build || !List::Advance || !List::Primary || !List::Secondary || !List::Laser ||
                !black::SceneEffects::Current || !black::Resources::FindTexture)
                return false;
            return Hooks.HookFunction(List::Initialize, [this](auto&, GPointer<List> list)
            {
                Beams.Reset(*list);
                const auto resources = black::Resources::Get();
                const std::array names = { List::Primary.GetPointer(), List::Secondary.GetPointer(), List::Laser.GetPointer() };
                for (std::size_t i = 0; i < names.size(); ++i)
                    list->Textures[i] = resources ? black::Resources::FindTexture(resources, names[i]).As<const black::DrawTexture>() : nullptr;
                return true;
            }) && Hooks.HookFunction(List::Build, [this](auto&, GPointer<void> destination, GPointer<const black::Vector4> end, GPointer<const black::Vector4> start, std::uint32_t kind, std::uint32_t crossed)
            {
                const auto scene = *black::SceneEffects::Current;
                if (!scene || !start || !end)
                    return;
                const auto base = GPointer<List>::Of(&scene->Streaks);
                const auto slot = List::Segment(destination.GetAddress() - base.GetAddress());
                Beams.Set(slot, *start, *end, kind, (crossed & 0xFF) != 0);
            }) && Hooks.HookFunction(List::Advance, [](auto&, GPointer<List> list)
            {
                TracerBatch::Advance(*list);
            });
        }

        /// @param device Frame recorder synchronized with presentation.
        /// @return Whether all three consecutive groups can share one submission.
        bool BindDecals(host::d3d::Direct3D& device)
        {
            using black::DecalList;
            if (!DecalList::Initialize || !DecalList::TextureName || !DecalList::Atlas || !black::Resources::FindTexture ||
                !DecalList::Begin || !DecalList::World || !DecalList::Props || !DecalList::Parts)
                return false;

            // USA 0x164850 also prefills 512 temporary quad vertices. Only the atlas survives in this path.
            return Hooks.HookFunction(DecalList::Initialize, [](auto&)
            {
                const auto resources = black::Resources::Get();
                *DecalList::Atlas = resources ? black::Resources::FindTexture(resources, DecalList::TextureName.GetPointer()).As<const black::DrawTexture>() : nullptr;
                return true;
            }) && Hooks.HookFunction(DecalList::Begin, [this](auto&, GPointer<const black::GameCamera> camera)
            {
                const auto* display = black::Display::Get();
                Impacts.Begin(display ? display->View.Position : std::array<float, 3>{}, display && camera ? camera->DistanceScale : 0.f);
            }) && Hooks.HookFunction(DecalList::World, [this](auto&, GPointer<const DecalList> list)
            {
                if (list)
                    Impacts.CollectWorld(*list);
            }) && Hooks.HookFunction(DecalList::Props, [this](auto&, GPointer<const DecalList> list)
            {
                if (list)
                    Impacts.CollectProps(*list);
            }) && Hooks.HookFunction(DecalList::Parts, [this, &device](auto&, GPointer<const DecalList> list)
            {
                const auto* display = black::Display::Get();
                if (!display || !list)
                    return;
                Impacts.CollectParts(*list);
                device.RecordFrame([&](auto& surface)
                {
                    const auto size = surface.Begin();
                    if (!size.Width || !size.Height)
                        return;
                    Decals.Textures[0] = Images.Bind(*DecalList::Atlas);
                    auto view = SceneView(*display, graphics::Decals.Value, size);
                    view.Fog = Fog;
                    const auto result = Composition.Render(view);
                    if (!result && !DecalsFailed)
                    {
                        Logger::Warn("graphics: impact decals unavailable ({})", static_cast<unsigned>(result.error()));
                        DecalsFailed = true;
                    }
                });
            });
        }

        /// Gather visible static surfaces and moving contact planes without holding the frame lock.
        /// @param list Ordered contact points for this view.
        /// @return Footprint image selected from the current level dictionaries.
        GPointer<const black::DrawTexture> CollectShadows(const black::ShadowList& list)
        {
            Receivers.Clear();
            const auto resources = black::Resources::Get();
            if (!resources || list.Count <= 0 || static_cast<std::size_t>(list.Count) > list.Items.size())
                return nullptr;
            const auto image = black::Resources::FindTexture(resources, black::ShadowList::TextureName.GetPointer());
            if (!image)
                return nullptr;
            const auto* world = black::World::Get();
            const GPointer<std::array<float, 4>> sphere(Sphere.GetAddress());
            for (const auto& item : std::span(list.Items).first(static_cast<std::size_t>(list.Count)))
            {
                if (!(item.Opacity > 0.f))
                    continue;
                if (item.Kind >= 2)
                {
                    Receivers.Add(item);
                    continue;
                }
                if (!world)
                    continue;
                const auto slot = std::ranges::find(world->Slots, item.Unit, &black::UnitSlot::Resident);
                if (slot == world->Slots.end() || slot->State != black::UnitSlot::Ready || !slot->Geometry || !slot->Geometry->Tree)
                    continue;
                *sphere = { item.Position[0], item.Position[1], item.Position[2], 0.5f };
                black::ShadowList::Query(slot->Geometry->Tree, sphere, black::ShadowList::Visit.GetFunction(), GPointer<const black::Shadow>::Of(&item));
            }
            return image.As<const black::DrawTexture>();
        }

        /// Retire the remaining resident buffers and programs in command order.
        ~State()
        {
            for (const auto& [address, strip] : Strips)
                Release(strip);
            // Shared fragment programs belong to Surface, Tracers and WeaponDraw.
            Recorder.DestroyShader(Reflective.Velocity.Vertex);
            Recorder.DestroyShader(Character.Velocity.Vertex);
            Recorder.DestroyShader(Reflective.Pipeline.VertexShader);
            Recorder.DestroyShader(Muzzle.Pipeline.VertexShader);
            Recorder.DestroyShader(Character.Pipeline.VertexShader);
            Recorder.DestroyShader(TintShader);
            for (const auto* draw : { &WeaponDraw, &Water, &Gloss, &World, &Color, &Surface, &Volume, &Ground, &Sky, &Shadows, &Decals, &Glass, &Tracers, &Particles, &Sparks })
            {
                Recorder.DestroyShader(draw->Velocity.Vertex);
                Recorder.DestroyShader(draw->Velocity.Fragment);
                Recorder.DestroyShader(draw->Pipeline.VertexShader);
                Recorder.DestroyShader(draw->Pipeline.FragmentShader);
            }
        }

        /// @param geometry Strip no longer in the resident set.
        void Release(const Geometry& geometry)
        {
            Recorder.DestroyBuffer(geometry.Indices.Buffer);
            Recorder.DestroyBuffer(geometry.Vertices.Buffer);
        }

        /// @param kind Rigid material type.
        /// @return Matching draw template or null for an unsupported program.
        render::DrawCall* RigidProgram(std::uint8_t kind) noexcept
        {
            switch (kind)
            {
            case 0:
            case 15: // USA 0x171290 selects the same shaders and texture layout as 0x1712F0.
                return &Color;
            case 1:
                return &World;
            case 2:
                return &Surface;
            case 4:
                return &Reflective;
            case 8:
                return &Gloss;
            case 10:
                return &Volume;
            default:
                return nullptr;
            }
        }

        /// @param owner Provider of this view's instances.
        /// @param layer Opaque or depth-ordered world geometry.
        void PrepareWorld(graphics::Provider& owner, Layer& layer)
        {
            const auto frame = Recorder.GetFrameIndex();
            const auto prepare = [&](const black::DrawEntry& entry, bjit::guest::Address identity, auto&& transform)
            {
                if (!entry.Mesh || !entry.Material)
                    return;
                const auto& mesh = *entry.Mesh;
                const auto kind = entry.Material->Kind;
                auto* draw = RigidProgram(kind);
                if (!draw || !draw->Pipeline.VertexShader || !draw->Pipeline.FragmentShader || mesh.Stride != draw->Pipeline.Bindings[0].Stride ||
                    mesh.Count <= 0 || !Physical(mesh.Strips.GetAddress(), sizeof(black::DrawStrip) * mesh.Count))
                    return;
                render::TextureBinding base;
                render::TextureBinding light;
                if (kind == 10)
                {
                    if (!entry.Parameters)
                        return;
                }
                else if (kind == 1 || kind == 8)
                {
                    const auto& material = *reinterpret_cast<const black::WorldMaterial*>(entry.Material.Get());
                    base = Images.Bind(material.Base);
                    light = Images.Bind(material.Light);
                    if (!light.Texture)
                        return;
                }
                else
                {
                    const auto& material = *reinterpret_cast<const black::SurfaceMaterial*>(entry.Material.Get());
                    base = kind == 0 || kind == 15 ? Images.Bind(material.Base) : Images.Bind(material.Base, material.Header.Palette);
                }
                if (kind != 10 && !base.Texture)
                    return;
                auto& rigid = layer.Transforms[identity];
                if (!rigid.Object.Generation || rigid.Frame != frame)
                {
                    const graphics::Pose pose = { transform(), {} };
                    if (!rigid.Object.Generation)
                    {
                        const auto object = owner.Spawn(pose);
                        if (!object)
                            return;
                        rigid.Object = *object;
                    }
                    else if (!owner.Update(rigid.Object, pose))
                        return;
                    rigid.Frame = frame;
                }
                Pending.push_back({ *draw, entry, base, rigid.Object, light });
            };
            if (layer.ID == graphics::Casings)
            {
                for (const auto& item : Cases)
                    prepare(item.Entry, item.Slot, [&]
                    {
                        return item.Pose;
                    });
            }
            else
            {
                for (std::size_t i = 0; i < Entries.size(); ++i)
                {
                    const auto index = layer.Order.empty() ? i : static_cast<std::size_t>(layer.Order[i].Index);
                    if (index >= Entries.size() || !Entries[index].Transform)
                        continue;
                    const auto& entry = Entries[index];
                    prepare(entry, entry.Transform.GetAddress(), [&]
                    {
                        return SceneTransform(*entry.Transform);
                    });
                }
            }
            std::erase_if(layer.Transforms, [&](const auto& item)
            {
                if (item.second.Object.Generation && item.second.Frame == frame)
                    return false;
                if (item.second.Object.Generation)
                    static_cast<void>(owner.Destroy(item.second.Object));
                return true;
            });
        }

        /// @param view Camera for the active ground-cover pass.
        void RecordGround(const graphics::View& view)
        {
            if (!Field || !Field->Definition || !Field->Material || !Ground.Pipeline.VertexShader || !Ground.Pipeline.FragmentShader)
                return;
            const auto& mesh = *Field->Definition;
            if (mesh.Stride != sizeof(black::GrassVertex) || mesh.Count < 1 || !Physical(mesh.Strips.GetAddress(), sizeof(black::DrawStrip)))
                return;
            auto& geometry = Strips[mesh.Strips.GetAddress()];
            geometry.Frame = Recorder.GetFrameIndex();
            const auto& strip = *mesh.Strips;
            if (!geometry.Bind(Recorder, Watch, mesh, strip))
                return;
            Ground.Textures[0] = Images.Bind(Field->Material->Base);
            if (!Ground.Textures[0].Texture)
                return;
            if (!geometry.Cover)
                geometry.Cover = std::make_unique<GroundCover>(Recorder);
            Ground.VertexBuffers[0].Buffer = geometry.Vertices.Buffer;
            const auto submitted = geometry.Cover->Record(Watch, view, *Field, *black::GrassField::Brightness, Ground, geometry.Indices.Buffer, strip.Count, -static_cast<std::int32_t>(geometry.First));
            if (submitted && !GroundReported)
            {
                Logger::Info("graphics: ground cover submitted {} patches in one batch", submitted);
                GroundReported = true;
            }
        }

        /// @param frame Admitted picture index.
        /// @param size Active raster extent.
        /// @param display Active camera and visible lists.
        /// @param list Title entries for this pass.
        /// @param layer Persistent view state.
        void Render(std::uint64_t frame, render::Extent size, const black::Display& display, const black::DrawList& list, Layer& layer)
        {
            if (frame == layer.LastFrame || !size.Width || !size.Height)
                return;
            auto view = SceneView(display, layer.ID.Value, size, frame != layer.LastFrame + 1);
            view.Fog = Fog;
            Eye = display.View.Position;
            // Rigid reflections use the unmirrored camera frame. The view transform has a negated lateral axis.
            const auto& camera = display.View.WorldToView;
            ReflectionBasis = { { { -camera[0], -camera[4], -camera[8], 0.f }, { camera[1], camera[5], camera[9], 0.f }, { camera[2], camera[6], camera[10], 0.f } } };
            layer.LastFrame = frame;
            if (list.Entries && list.Count <= list.Capacity)
            {
                Entries = { list.Entries.Get(), list.Count };
                layer.Sort(list);
            }
            Local = layer.ID == graphics::Viewmodel && !Entries.empty() && Entries.front().Transform && std::ranges::all_of(Entries, [&](const auto& entry)
            {
                return entry.Transform.GetAddress() == Entries.front().Transform.GetAddress();
            });
            if (Local)
                view = view.RelativeTo(SceneTransform(*Entries.front().Transform));
            Active = &layer;
            const auto result = Composition.Render(view);
            Active = nullptr;
            Entries = {};
            Pending.clear();
            if (Cleaned != frame)
            {
                Cleaned = frame;
                Images.EndFrame();
                const auto current = Recorder.GetFrameIndex();
                std::erase_if(Strips, [&](const auto& item)
                {
                    if (current - item.second.Frame <= 1)
                        return false;
                    Release(item.second);
                    return true;
                });
            }
            if (!result && !layer.Failed)
            {
                Logger::Warn("graphics: scene unavailable ({})", static_cast<unsigned>(result.error()));
                layer.Failed = true;
            }
        }
    };

    SceneRenderer::SceneRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders) :
        state(std::make_unique<State>(session, composition))
    {
        auto& data = *state;
        const auto vertex = [&](const char* file)
        {
            const auto module = graphics::LoadShader(data.Recorder, render::ShaderStage::Vertex, shaders / file);
            if (!module)
                Logger::Warn("graphics: unavailable shader {}", file);
            return module;
        };
        const auto fragment = [&](const char* file)
        {
            const auto module = graphics::LoadShader(data.Recorder, render::ShaderStage::Fragment, shaders / file);
            if (!module)
                Logger::Warn("graphics: unavailable shader {}", file);
            return module;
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
        setup(data.WeaponDraw, vertex("Skin.vert.spv"), fragment("Reflect.frag.spv"));
        setup(data.Reflective, vertex("Reflect.vert.spv"), data.WeaponDraw.Pipeline.FragmentShader);
        setup(data.Water, vertex("Water.vert.spv"), fragment("Water.frag.spv"));
        setup(data.Gloss, vertex("Gloss.vert.spv"), fragment("Gloss.frag.spv"));
        setup(data.World, vertex("World.vert.spv"), fragment("World.frag.spv"));
        setup(data.Color, vertex("Color.vert.spv"), fragment("Color.frag.spv"));
        setup(data.Volume, vertex("LightVolume.vert.spv"), fragment("LightVolume.frag.spv"));
        setup(data.Surface, vertex("Surface.vert.spv"), fragment("Surface.frag.spv"));
        setup(data.Character, vertex("Character.vert.spv"), data.Surface.Pipeline.FragmentShader);
        if (data.Recorder.GetCapabilities().Velocity)
        {
            data.World.Velocity = { vertex("WorldVelocity.vert.spv"), fragment("WorldVelocity.frag.spv") };
            data.Gloss.Velocity = { vertex("GlossVelocity.vert.spv"), fragment("GlossVelocity.frag.spv") };
            data.Color.Velocity = { vertex("ColorVelocity.vert.spv"), fragment("ColorVelocity.frag.spv") };
            data.Surface.Velocity = { vertex("SurfaceVelocity.vert.spv"), fragment("SurfaceVelocity.frag.spv") };
            data.WeaponDraw.Velocity = { vertex("SkinVelocity.vert.spv"), fragment("ReflectVelocity.frag.spv") };
            data.Reflective.Velocity = { vertex("ReflectVelocity.vert.spv"), data.WeaponDraw.Velocity.Fragment };
            data.Character.Velocity = { vertex("CharacterVelocity.vert.spv"), data.Surface.Velocity.Fragment };
        }
        setup(data.Ground, vertex("GroundCover.vert.spv"), fragment("GroundCover.frag.spv"));
        setup(data.Glass, vertex("Glass.vert.spv"), fragment("Glass.frag.spv"));
        setup(data.Tracers, vertex("Tracer.vert.spv"), fragment("Tracer.frag.spv"));
        setup(data.Muzzle, vertex("Muzzle.vert.spv"), data.Tracers.Pipeline.FragmentShader);
        setup(data.Decals, vertex("Decal.vert.spv"), fragment("Decal.frag.spv"));
        setup(data.Shadows, vertex("Shadow.vert.spv"), fragment("Shadow.frag.spv"));
        setup(data.Sky, vertex("Sky.vert.spv"), fragment("Sky.frag.spv"));
        if (!data.Hooks.HookFunction(black::DrawPalette::Select, [this, device = session.Direct3D](auto&, std::uint32_t stage, GPointer<const black::DrawPalette> palette)
        {
            device->RecordFrame([&](auto&)
            {
                state->Images.SelectPalette(stage, palette);
            });
        }))
            Logger::Warn("graphics: palette selection unavailable");
        data.Interface.SetShaders(vertex("Interface.vert.spv"), fragment("Interface.frag.spv"));
        if (!data.Interface.Install(data.Hooks, *session.Direct3D))
            Logger::Warn("graphics: interface batches unavailable");
        data.Blur.SetShaders(vertex("CameraBlur.vert.spv"), fragment("CameraReduce.frag.spv"), fragment("CameraComposite.frag.spv"));
        data.Glow.SetShaders(fragment("GlowBlur.frag.spv"), fragment("GlowScale.frag.spv"));
        data.TintShader = fragment("Tint.frag.spv");
        setup(data.Particles, vertex("Particle.vert.spv"), fragment("Particle.frag.spv"));
        setup(data.Sparks, vertex("Sparks.vert.spv"), fragment("Sparks.frag.spv"));
        if (data.Recorder.GetCapabilities().Velocity)
        {
            data.Ground.Velocity.Fragment = fragment("GroundCoverVelocity.frag.spv");
            data.Water.Velocity.Fragment = fragment("WaterVelocity.frag.spv");
            data.Glass.Velocity.Fragment = fragment("GlassVelocity.frag.spv");
            data.Tracers.Velocity.Fragment = fragment("TracerVelocity.frag.spv");
            data.Muzzle.Velocity.Fragment = data.Tracers.Velocity.Fragment;
            data.Particles.Velocity.Fragment = fragment("ParticleVelocity.frag.spv");
            data.Sparks.Velocity.Fragment = fragment("SparksVelocity.frag.spv");
        }
        data.Sparks.Pipeline.PrimitiveTopology = render::Topology::Triangles;
        // USA 0x16DD00 uses source alpha additive blending and keeps the scene depth.
        SetSurfaceState(data.Sparks, 0x15);
        GroundCover::SetLayout(data.Ground.Pipeline);
        // USA 0x17705D enables depth writes, disables culling and selects source alpha blending.
        SetSurfaceState(data.Ground, 0x12);
        SetSkinLayout(data.WeaponDraw.Pipeline);
        SetSkinLayout(data.Character.Pipeline);
        auto& layout = data.World.Pipeline;
        auto& volume = data.Volume.Pipeline;
        using black::LightVolumeVertex;
        volume.BindingCount = 1;
        volume.Bindings[0].Stride = sizeof(LightVolumeVertex);
        volume.AttributeCount = 3;
        volume.Attributes[0] = { 0, 0, { render::VertexComponent::Float32, 3 }, offsetof(LightVolumeVertex, Position) };
        volume.Attributes[1] = { 1, 0, { render::VertexComponent::UInt32, 1 }, offsetof(LightVolumeVertex, Normal) };
        volume.Attributes[2] = { 2, 0, { render::VertexComponent::UNorm8BGRA, 4 }, offsetof(LightVolumeVertex, Tint) };
        using black::WorldVertex;
        using render::VertexComponent;
        layout.BindingCount = 1;
        layout.Bindings[0].Stride = sizeof(WorldVertex);
        layout.AttributeCount = 3;
        layout.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(WorldVertex, Position) };
        layout.Attributes[1] = { 1, 0, { VertexComponent::Float32, 2 }, offsetof(WorldVertex, UV) };
        layout.Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(WorldVertex, LightUV) };
        using black::GlossVertex;
        auto& gloss = data.Gloss.Pipeline;
        gloss.BindingCount = 1;
        gloss.Bindings[0].Stride = sizeof(GlossVertex);
        gloss.AttributeCount = 3;
        gloss.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(GlossVertex, Position) };
        gloss.Attributes[1] = { 1, 0, { VertexComponent::Float32, 2 }, offsetof(GlossVertex, UV) };
        gloss.Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(GlossVertex, LightUV) };
        using black::SurfaceVertex;
        for (auto* pipeline : { &data.Color.Pipeline, &data.Surface.Pipeline, &data.Reflective.Pipeline })
        {
            const bool tint = pipeline == &data.Color.Pipeline;
            pipeline->BindingCount = 1;
            pipeline->Bindings[0].Stride = sizeof(SurfaceVertex);
            pipeline->AttributeCount = 3;
            pipeline->Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(SurfaceVertex, Position) };
            pipeline->Attributes[1] = { 1, 0, tint ? render::VertexFormat{ VertexComponent::UNorm8BGRA, 4 } : render::VertexFormat{ VertexComponent::UInt32, 1 }, offsetof(SurfaceVertex, Attribute) };
            pipeline->Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(SurfaceVertex, UV) };
        }
        auto& water = data.Water;
        water.Pipeline.BindingCount = 1;
        water.Pipeline.Bindings[0].Stride = sizeof(SurfaceVertex);
        water.Pipeline.AttributeCount = 2;
        water.Pipeline.Attributes[0] = data.Color.Pipeline.Attributes[0];
        water.Pipeline.Attributes[1] = data.Color.Pipeline.Attributes[2];
        water.Textures[0].Sampler.U = water.Textures[0].Sampler.V = render::AddressMode::ClampToEdge;
        water.State.Cull = render::CullMode::None;
        data.BindWater(session);
        if (!state->Hooks.HookFunction(black::DrawList::Draw, [this, device = session.Direct3D](auto&, GPointer<black::DrawList> list)
        {
            const auto* display = black::Display::Get();
            if (!display || !list)
                return;
            if (list->Index >= state->Lists.size())
            {
                Logger::Warn("graphics: invalid display list {}", list->Index);
                return;
            }
            device->RecordFrame([&](auto& surface)
            {
                auto& layer = state->Lists[list->Index];
                if (!list->Count && layer.Transforms.empty() && layer.Actors.empty() && !state->Composition.HasOtherProducer(layer.ID, *this))
                    return;
                state->Render(surface.GetPictureIndex(), surface.Begin(), *display, *list, layer);
            });
        }))
            Logger::Warn("graphics: scene lists unavailable");
        if (!data.Hooks.HookFunction(black::FogSettings::Apply, [this, device = session.Direct3D](auto&, GPointer<const black::FogSettings> settings, GPointer<const std::array<float, 3>> color, float density)
        {
            const auto fog = SceneFog(settings->Distance, *color, density);
            device->RecordFrame([&](auto&)
            {
                state->Fog = fog;
            });
        }))
            Logger::Warn("graphics: scene fog unavailable");
        // Collect runs the title's visibility tests and updates wind without entering the XDK.
        if (!black::UnitGrass::Collect || !black::UnitGrass::Draw || !black::GrassField::Brightness ||
            !data.Hooks.HookFunction(black::GrassField::Submit, [this, device = session.Direct3D](auto&, GPointer<black::GrassField> field)
        {
            const auto* display = black::Display::Get();
            if (display && field->VisibleCount && field->VisibleCount <= field->Visible.size())
            {
                device->RecordFrame([&](auto& surface)
                {
                    const auto size = surface.Begin();
                    if (!size.Width || !size.Height)
                        return;
                    state->Field = field.Get();
                    auto view = SceneView(*display, graphics::GroundCover.Value, size, false);
                    view.Fog = state->Fog;
                    const auto result = state->Composition.Render(view);
                    state->Field = nullptr;
                    if (!result && !state->GroundFailed)
                    {
                        Logger::Warn("graphics: ground cover unavailable ({})", static_cast<unsigned>(result.error()));
                        state->GroundFailed = true;
                    }
                });
            }
            field->VisibleCount = 0;
        }) ||
            !data.Hooks.HookFunction(black::UnitGrass::Draw, [](auto&, GPointer<black::UnitGrass> unit)
        {
            black::UnitGrass::Collect(unit);
        }))
            Logger::Warn("graphics: ground cover routines unavailable");
        // Keep the allocation and both consumers together. The native dome needs no XDK resources.
        using black::Sky;
        if (!Sky::Gradient || !Sky::Clouds || !Sky::Overcast || !Sky::Planar || !Sky::Draw || !Sky::Prepare || !Sky::Initialize ||
            !data.Hooks.HookFunction(Sky::Draw, [this, device = session.Direct3D](auto&, GPointer<const std::array<float, 3>> tint)
        {
            const auto* display = black::Display::Get();
            if (!display)
                return;
            device->RecordFrame([&](auto& surface)
            {
                const auto size = surface.Begin();
                if (!size.Width || !size.Height)
                    return;
                state->SelectSky(*tint);
                const auto result = state->Composition.Render(SceneView(*display, graphics::Sky.Value, size));
                if (!result && !state->SkyFailed)
                {
                    Logger::Warn("graphics: sky pass unavailable ({})", static_cast<unsigned>(result.error()));
                    state->SkyFailed = true;
                }
            });
        }) ||
            !data.Hooks.HookFunction(Sky::Prepare, [this, device = session.Direct3D](auto&, GPointer<const std::array<float, 3>> tint)
        {
            device->RecordFrame([&](auto&)
            {
                state->Dome.Prepare(*tint);
            });
        }) ||
            !data.Hooks.HookFunction(Sky::Initialize, [](auto&)
        {
            *Sky::Gradient = nullptr;
            *Sky::Clouds = nullptr;
            *Sky::Overcast = nullptr;
        }))
            Logger::Warn("graphics: sky routines unavailable");
        using black::ShadowList;
        if (!ShadowList::Draw || !ShadowList::Visit || !ShadowList::Query || !ShadowList::TextureName || !black::Resources::FindTexture ||
            !data.Sphere.Reserve(*session.Runner.Machine, sizeof(std::array<float, 4>)) ||
            !data.Hooks.HookFunction(ShadowList::Draw, [this, device = session.Direct3D](auto&, GPointer<const ShadowList> list)
        {
            const auto* display = black::Display::Get();
            if (!display || !list)
                return;
            const auto image = state->CollectShadows(*list);
            device->RecordFrame([&](auto& surface)
            {
                const auto size = surface.Begin();
                if (!size.Width || !size.Height)
                    return;
                state->Shadows.Textures[0] = image ? state->Images.Bind(image) : render::TextureBinding{};
                const auto result = state->Composition.Render(SceneView(*display, graphics::ContactShadows.Value, size));
                if (!result && !state->ShadowsFailed)
                {
                    Logger::Warn("graphics: contact shadows unavailable ({})", static_cast<unsigned>(result.error()));
                    state->ShadowsFailed = true;
                }
            });
        }) ||
            !data.Hooks.HookFunction(ShadowList::Visit, [this](auto&, GPointer<const black::ShadowReceiver> face, GPointer<const black::Shadow> shadow)
        {
            if (face && shadow)
                state->Receivers.Add(*shadow, *face);
            return true;
        }))
            Logger::Warn("graphics: contact shadow routines unavailable");
        if (!data.BindDecals(*session.Direct3D))
            Logger::Warn("graphics: impact decal routines unavailable");
        if (!black::CasingList::Draw || !data.Hooks.HookFunction(black::CasingList::Draw, [this, device = session.Direct3D](auto&, GPointer<const black::CasingList> pool)
        {
            const auto* display = black::Display::Get();
            const auto* world = black::World::Get();
            if (!pool || !world || !display)
                return;
            device->RecordFrame([&](auto& surface)
            {
                CollectCasings(state->Cases, *pool, GPointer<const black::DrawLighting>::Of(&world->Local.Lighting));
                if (!state->Cases.empty() || !state->Cartridges.Transforms.empty() || state->Composition.HasOtherProducer(graphics::Casings, *this))
                    state->Render(surface.GetPictureIndex(), surface.Begin(), *display, {}, state->Cartridges);
                state->Cases.clear();
            });
        }))
            Logger::Warn("graphics: casing pool unavailable");
        if (!data.BindWeaponEffects(*session.Direct3D))
            Logger::Warn("graphics: weapon effect initialization unavailable");
        if (!data.BindTracers())
            Logger::Warn("graphics: tracer routines unavailable");
        if (!data.BindEffects(*session.Direct3D, *this))
            Logger::Warn("graphics: scene effects unavailable");
        if (!data.BindTint(*session.Direct3D))
            Logger::Warn("graphics: tint routine unavailable");
        constexpr std::array Views = { graphics::Water, graphics::ReflectedSky, graphics::LateWorld, graphics::SecondaryLightVolumes, graphics::SecondaryEmissions, graphics::Casings, graphics::MuzzleFlash, graphics::ScreenTint, graphics::ParticleGlow, graphics::ParticleHalo, graphics::Particles, graphics::SecondaryParticles, graphics::LightVolumes, graphics::Glass, graphics::Tracers, graphics::Decals, graphics::ContactShadows, graphics::Sky, graphics::Sparks, graphics::World, graphics::Characters, graphics::Translucent, graphics::GroundCover, graphics::Viewmodel };
        static_assert(std::ranges::all_of(Views, [](Identifier id)
        {
            return id.Value != 0;
        }));
        if (!composition.Attach(*this, 0, Views))
            Logger::Error("graphics: scene registration failed");
    }

    MaterialImages& SceneRenderer::GetImages() noexcept
    {
        return state->Images;
    }

    SceneRenderer::~SceneRenderer()
    {
        state->Composition.Detach(*this);
    }

    void SceneRenderer::Prepare(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        if (!data.Active || data.Active->ID.Value != view.ID)
            return;
        auto& layer = *data.Active;
        if (layer.ID != graphics::Characters && layer.ID != graphics::Viewmodel)
        {
            data.PrepareWorld(owner, layer);
            return;
        }
        auto& draw = layer.ID == graphics::Characters ? data.Character : data.WeaponDraw;
        if (!draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader)
            return;
        const auto kind = layer.ID == graphics::Characters ? 5 : 7;
        std::size_t used = 0;
        for (std::size_t i = 0; i < data.Entries.size(); ++i)
        {
            const auto index = layer.Order.empty() ? i : static_cast<std::size_t>(layer.Order[i].Index);
            if (index >= data.Entries.size())
                continue;
            const auto& entry = data.Entries[index];
            if (!entry.Mesh || !entry.Transform || !entry.Material || entry.Material->Kind != kind)
                continue;
            const auto& mesh = *entry.Mesh;
            if (mesh.Stride != sizeof(black::SkinVertex) || mesh.Count <= 0 || !Physical(mesh.Strips.GetAddress(), sizeof(black::DrawStrip) * mesh.Count))
                continue;
            const auto& material = *reinterpret_cast<const black::SkinMaterial*>(entry.Material.Get());
            if (material.Joints <= 0)
                continue;
            const auto base = data.Images.Bind(material.Base);
            if (!base.Texture)
                continue;
            const auto count = static_cast<std::size_t>(material.Joints);
            const auto skeleton = material.Skeleton.GetAddress();
            const PoseKey key = { material.Remap.GetAddress(), material.InverseBind.GetAddress(), entry.Transform.GetAddress(), count };
            const auto active = std::span(layer.Actors).first(used);
            const auto samePose = [&](const auto& actor)
            {
                return actor.Key == key && actor.Skeleton == skeleton;
            };
            if (const auto it = std::ranges::find_if(active, samePose); it != active.end())
            {
                data.Pending.push_back({ draw, entry, base, it->Object });
                continue;
            }
            if (!Physical(skeleton, sizeof(black::DrawTransform)) || !Physical(key.Remap, count * sizeof(std::uint32_t)) || !Physical(key.Bind, count * sizeof(black::DrawTransform)))
                continue;
            const std::span remap(material.Remap.Get(), count);
            const auto [low, high] = std::ranges::minmax(remap, {}, [](auto word)
            {
                return static_cast<std::int32_t>(word);
            });
            const auto first = static_cast<std::int32_t>(low);
            const auto last = static_cast<std::int32_t>(high);
            constexpr std::int64_t Stride = sizeof(black::DrawTransform);
            const auto begin = std::int64_t(skeleton) + first * Stride;
            const auto end = std::int64_t(skeleton) + (std::int64_t(last) + 1) * Stride;
            if (begin < MemoryWatch::PhysicalWindow || end > MemoryWatch::PhysicalWindow + MemoryWatch::PhysicalSize)
                continue;
            const auto* matrices = bjit::guest::ToPointer<const black::DrawTransform>(static_cast<bjit::guest::Address>(begin));
            const auto bones = static_cast<std::size_t>((end - begin) / Stride);
            const auto palette = std::span(data.Matrices).first(count);
            if (!BuildSkinPalette({ matrices, bones }, first, remap, { material.InverseBind.Get(), count }, palette))
                continue;
            const graphics::Pose pose = { data.Local ? graphics::Affine{} : SceneTransform(*entry.Transform), palette };
            // A change of draw order must not transfer one character's history to another.
            const auto remaining = std::span(layer.Actors).subspan(used);
            const auto existing = std::ranges::find(remaining, key, &Actor::Key);
            if (existing == remaining.end())
            {
                layer.Actors.emplace_back();
                std::swap(layer.Actors[used], layer.Actors.back());
            }
            else
                std::swap(layer.Actors[used], *existing);
            auto& actor = layer.Actors[used];
            if (!actor.Object.Generation)
            {
                const auto spawned = owner.Spawn(pose);
                if (!spawned)
                    continue;
                actor = { key, skeleton, *spawned };
            }
            else if (!owner.Update(actor.Object, pose))
                continue;
            actor.Skeleton = skeleton;
            ++used;
            data.Pending.push_back({ draw, entry, base, actor.Object });
        }
        while (layer.Actors.size() > used)
        {
            static_cast<void>(owner.Destroy(layer.Actors.back().Object));
            layer.Actors.pop_back();
        }
    }

    void SceneRenderer::Record(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        if (view.ID == graphics::MuzzleFlash.Value)
        {
            const auto* world = black::World::Get();
            if (data.Flash && world)
                RecordMuzzleFlash(data.Recorder, data.Images, *data.Flash, world->Local, view, data.Muzzle);
            return;
        }
        if (view.ID == graphics::ScreenTint.Value)
        {
            if (data.Picture && data.Tint && !TintFilter::Record(*data.Picture, data.TintShader, *data.Tint) && !data.TintFailed)
            {
                Logger::Warn("graphics: tint shader unavailable");
                data.TintFailed = true;
            }
            return;
        }
        if (view.ID == graphics::Particles.Value || view.ID == graphics::ParticleGlow.Value || view.ID == graphics::ParticleHalo.Value || view.ID == graphics::SecondaryParticles.Value)
        {
            using List = black::ParticleQueues;
            const auto* display = black::Display::Get();
            if (!display || !display->ParticleCamera || !List::Current || !List::Time)
                return;
            std::size_t index = 0;
            if (view.ID == graphics::ParticleGlow.Value)
                index = 1;
            else if (view.ID == graphics::ParticleHalo.Value)
                index = 2;
            else if (view.ID == graphics::SecondaryParticles.Value)
                index = 3;
            const auto count = data.Sprites.RecordList(data.Images, *List::Current, index, *List::Time, *display->ParticleCamera, display->View.WorldToView, view, data.Particles);
            if (count && !data.ParticlesReported)
            {
                Logger::Info("graphics: recorded {} live particles", count);
                data.ParticlesReported = true;
            }
            return;
        }
        if (view.ID == graphics::Glass.Value)
        {
            const auto* display = black::Display::Get();
            if (!data.Panes || !display)
                return;
            const auto& camera = display->View;
            const auto count = data.Windows.Record(data.Images, *data.Panes, camera.Position, { -camera.WorldToView[0], -camera.WorldToView[8] }, view, data.Glass);
            if (count && !data.GlassReported)
            {
                Logger::Info("graphics: {} glass surfaces submitted", count);
                data.GlassReported = true;
            }
            return;
        }
        if (view.ID == graphics::Tracers.Value)
        {
            const auto count = data.Shots ? data.Beams.Record(data.Images, *data.Shots, view, data.Tracers) : 0;
            if (count && !data.TracersReported)
            {
                Logger::Info("graphics: {} projectile beams submitted", count);
                data.TracersReported = true;
            }
            return;
        }
        if (view.ID == graphics::Decals.Value)
        {
            const auto count = data.Impacts.Record(view, data.Decals);
            if (count && !data.DecalsReported)
            {
                Logger::Info("graphics: {} impact decals submitted", count);
                data.DecalsReported = true;
            }
            return;
        }
        if (view.ID == graphics::ContactShadows.Value)
        {
            const auto count = data.Receivers.Record(data.Recorder, view, data.Shadows);
            if (count && !data.ShadowsReported)
            {
                Logger::Info("graphics: {} contact shadow triangles in one batch", count);
                data.ShadowsReported = true;
            }
            return;
        }
        if (view.ID == graphics::Water.Value)
        {
            data.RecordWater(view);
            return;
        }
        if (view.ID == graphics::Sky.Value || view.ID == graphics::ReflectedSky.Value)
        {
            if (data.Dome.Record(view, data.Sky) && !data.SkyReported)
            {
                Logger::Info("graphics: sky dome submitted");
                data.SkyReported = true;
            }
            return;
        }
        if (view.ID == graphics::Sparks.Value)
        {
            const auto count = data.Trails.Record(data.Images, view, data.SparkProjection, data.Emitters, data.Sparks);
            if (count && !data.SparksReported)
            {
                Logger::Info("graphics: {} spark trails", count);
                data.SparksReported = true;
            }
            return;
        }
        if (view.ID == graphics::GroundCover.Value)
        {
            data.RecordGround(view);
            return;
        }
        if (!data.Active || data.Active->ID.Value != view.ID)
            return;
        auto& layer = *data.Active;
        constexpr std::array Unit = { 1.f, 1.f, 1.f, 1.f };
        const auto& gain = black::Display::LightingGain ? *black::Display::LightingGain : Unit;
        VolumeParameters volume;
        LitParameters lit = { view.Fog, {} };
        ColorParameters color = { view.Fog, 0.f };
        ReflectionParameters reflection = { view.Fog, {}, { data.Eye[0], data.Eye[1], data.Eye[2], 0.f }, {} };
        render::TextureBinding environment;
        bool resolved = false;
        // The common stationary case shares one version across adjacent strips.
        const WorldParameters stationary = { view.Fog, 0.f };
        const auto bytes = std::as_bytes(std::span(&stationary, 1));
        const render::UniformData world = { bytes, host::support::HashContents(bytes.data(), bytes.size()) };
        WorldParameters moving = stationary;

        struct GlossParameters
        {
            graphics::LinearFog Fog;  ///< Same atmosphere as the diffuse world program.
            std::array<float, 3> Eye; ///< World-space camera origin.
        };

        const GlossParameters gloss = { view.Fog, data.Eye };
        const auto frame = black::GameTimer::Frame ? *black::GameTimer::Frame : 0u;
        std::size_t submitted = 0;
        for (const auto& item : data.Pending)
        {
            auto& draw = item.Draw;
            const auto& material = *item.Entry.Material;
            draw.State.Viewport = draw.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
            SetSurfaceState(draw, material.Flags);
            if (material.Kind == 0 || material.Kind == 15)
            {
                color.Cutoff = SurfaceCutoff(material.Flags);
                draw.FragmentUniforms = { std::as_bytes(std::span(&color, 1)) };
            }
            else if (material.Kind == 8)
            {
                const auto& mapped = *item.Entry.Material.As<const black::GlossMaterial>();
                auto& slot = draw.Textures[2];
                slot = data.Images.Bind(mapped.Gloss);
                slot.Sampler.U = slot.Sampler.V = render::AddressMode::ClampToEdge;
                draw.FragmentUniforms = { std::as_bytes(std::span(&gloss, 1)) };
            }
            else if (material.Kind == 10)
            {
                volume.Lighting = VolumeLight(*item.Entry.Parameters.As<const black::LightVolume>(), *item.Entry.Transform, data.Eye, item.Entry.Auxiliary.As<const float>().Get());
                volume.Cutoff = SurfaceCutoff(material.Flags);
                draw.FragmentUniforms = { std::as_bytes(std::span(&volume, 1)) };
            }
            else if (material.Kind == 4 || material.Kind == 7)
            {
                if (!resolved)
                {
                    environment = data.Images.Bind(data.ReflectionMap);
                    resolved = true;
                }
                const auto light = SurfaceLight(material, item.Entry.Auxiliary.Get(), gain);
                if (material.Kind == 7)
                {
                    // USA 0x17173A uses the weapon frame even when the projection already incorporates it.
                    const auto& transform = *item.Entry.Transform;
                    std::copy_n(transform.Rows.begin(), 3, reflection.Basis.begin());
                    reflection.Lighting = WeaponLight(light, transform, black::EffectQuad::Illuminated && *black::EffectQuad::Illuminated);
                }
                else
                {
                    reflection.Basis = data.ReflectionBasis;
                    reflection.Lighting = light;
                }
                draw.FragmentUniforms = { std::as_bytes(std::span(&reflection, 1)) };
            }
            else if (material.Kind == 2 || material.Kind == 5)
            {
                lit.Lighting = SurfaceLight(material, item.Entry.Auxiliary.Get(), gain);
                draw.FragmentUniforms = { std::as_bytes(std::span(&lit, 1)) };
            }
            else
            {
                const auto mapping = item.Entry.Parameters.As<const black::WorldMapping>();
                if (mapping && mapping->Scroll)
                {
                    moving.Scroll = WorldScroll(mapping->Scroll, frame);
                    draw.FragmentUniforms = { std::as_bytes(std::span(&moving, 1)) };
                }
                else
                    draw.FragmentUniforms = world;
            }
            draw.Textures[0] = item.Base;
            draw.Textures[1] = material.Kind == 4 || material.Kind == 7 ? environment : item.Light;
            const auto& mesh = *item.Entry.Mesh;
            for (const auto& strip : std::span(mesh.Strips.Get(), static_cast<std::size_t>(mesh.Count)))
            {
                const auto offset = static_cast<std::uint32_t>((&strip - mesh.Strips.Get()) * sizeof(strip));
                auto& geometry = data.Strips[mesh.Strips.GetAddress() + offset];
                geometry.Frame = data.Recorder.GetFrameIndex();
                if (!geometry.Bind(data.Recorder, data.Watch, mesh, strip))
                    continue;
                draw.VertexBuffers[0].Buffer = geometry.Vertices.Buffer;
                const graphics::Section section = { item.Object, strip.Count, 0, -static_cast<std::int32_t>(geometry.First) };
                if (owner.Draw(0, draw, geometry.Indices.Buffer, std::span(&section, 1)))
                    ++submitted;
            }
            draw.FragmentUniforms = {};
        }
        if (submitted && !layer.Reported)
        {
            if (layer.ID == graphics::LightVolumes)
                Logger::Info("graphics: {} light volume strips submitted", submitted);
            else if (layer.ID == graphics::Casings)
                Logger::Info("graphics: {} casing strips submitted", submitted);
            else if (layer.ID == graphics::LateWorld)
                Logger::Info("graphics: {} late world strips submitted", submitted);
            else if (layer.ID == graphics::SecondaryLightVolumes || layer.ID == graphics::SecondaryEmissions)
                Logger::Info("graphics: {} secondary additive strips submitted", submitted);
            else if (layer.ID == graphics::World || layer.ID == graphics::Translucent)
                Logger::Info("graphics: {} submitted {} strips ({} meshes, {} transforms)", layer.ID == graphics::World ? "opaque world" : "translucent world", submitted, data.Pending.size(), layer.Transforms.size());
            else
                Logger::Info("graphics: {} scene submitted {} strips (distinct palettes = {})", layer.ID == graphics::Characters ? "character" : "first-person", submitted, layer.Actors.size());
            layer.Reported = true;
        }
    }
}
