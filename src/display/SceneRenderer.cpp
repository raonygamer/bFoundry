#include <foundry/display/SceneRenderer.hpp>
#include <foundry/graphics/FilterStack.hpp>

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
#include <foundry/display/ContactShadows.hpp>
#include <foundry/display/DecalBatch.hpp>
#include <foundry/display/GlassBatch.hpp>
#include <foundry/display/GroundCover.hpp>
#include <foundry/display/InterfaceBatch.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/MeshCache.hpp>
#include <foundry/display/MeshRenderer.hpp>
#include <foundry/display/MuzzleSprite.hpp>
#include <foundry/display/ParticleBatch.hpp>
#include <foundry/display/SceneDriver.hpp>
#include <foundry/display/SceneGlow.hpp>
#include <foundry/display/ScenePrograms.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/SkyDome.hpp>
#include <foundry/display/SparkTrails.hpp>
#include <foundry/display/TintFilter.hpp>
#include <foundry/display/TracerBatch.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/support/MemoryWatch.hpp>

#include <foundry/graphics/Shader.hpp>

#include <algorithm>
#include <limits>
#include <optional>

namespace foundry::display
{
    using host::support::MemoryWatch;
    namespace render = host::render;

    /// State owned by the title producer. Its lifetime is bounded by the renderer and guest machine.
    struct SceneRenderer::State
    {
        render::Renderer& Recorder;                    ///< Device resource owner.
        graphics::Composition& Composition;            ///< Shared producer registrations.
        MemoryWatch Watch;                             ///< Guest write generations shared across strips.
        std::optional<std::uint64_t> LastPicture;      ///< Most recent scene admission, independent of mesh count.
        MeshCache Meshes;                              ///< Shared resident vertex and index ranges.
        MaterialImages Images;                         ///< Resident title textures.
        InterfaceBatch Interface;                      ///< Title HUD, captions and menu layers.
        graphics::LinearFog Fog;                       ///< Last atmosphere selected for this scene.
        ScenePrograms Programs;                        ///< Scene shaders and layouts.
        MeshRenderer Geometry;                         ///< Independent mesh views.
        render::TargetHandle Reflected;                ///< Reduced colour borrowed until water submission.
        const black::Water* PlaneMeshes = nullptr;     ///< Borrowed during the water view.
        bool WaterReported = false;                    ///< Logged first submission.
        bool WaterFailed = false;                      ///< Logged first unavailable view.
        SkyDome Dome;                                  ///< Indexed sectors shared across views.
        bool SkyReported = false;                      ///< Logged the first sky submission.
        bool SkyFailed = false;                        ///< Logged an unavailable sky view.
        GAllocation Sphere;                            ///< Aligned title storage reused across synchronous receiver queries.
        ContactShadows Receivers;                      ///< Contact geometry collected before entering the recorder.
        bool ShadowsReported = false;                  ///< First nonempty batch logged.
        bool ShadowsFailed = false;                    ///< First unavailable shadow pass logged.
        DecalBatch Impacts;                            ///< Resident impact records and current prop transforms.
        bool DecalsReported = false;                   ///< First nonempty batch logged.
        bool DecalsFailed = false;                     ///< First unavailable pass logged.
        GlassBatch Windows;                            ///< Streamed panes and moving shards.
        const black::Glass* Panes = nullptr;           ///< Borrowed only while composing glass.
        bool GlassReported = false;                    ///< Logged the first nonempty view.
        bool GlassFailed = false;                      ///< Logged the first unavailable view.
        const black::MuzzleFlash* Flash = nullptr;     ///< Borrowed during the muzzle view.
        bool FlashFailed = false;                      ///< Logged an unavailable view.
        TracerBatch Beams;                             ///< Projectile endpoints retained across simulation steps.
        const black::Tracers* Shots = nullptr;         ///< Borrowed during synchronous tracer recording.
        bool TracersReported = false;                  ///< Logged the first group of beams.
        bool TracersFailed = false;                    ///< Logged the first unavailable view.
        render::FrameSurface* Picture = nullptr;       ///< Active picture during the filter callbacks.
        const black::ScreenTint* Tint = nullptr;       ///< Scene colours borrowed during recording.
        bool TintFailed = false;                       ///< Logged first unavailable pass.
        CameraFilter Blur;                             ///< Camera-dependent two-pass filter.
        SceneGlow Glow;                                ///< Persistent emission targets and colour history.
        SceneSchedule Schedule;                        ///< Compiled normal and focused view dependencies.
        std::function<bool()> Visible;                 ///< Visibility policy for the equipped item.
        bool Focused = false;                          ///< Schedule selected at the start of this picture.
        bool Deferred = false;                         ///< Previous frame drew the weapon after blur.
        bool GlowFailed = false;                       ///< Logged an unavailable effect.
        ParticleBatch Sprites;                         ///< Instanced scene and secondary view particles.
        bool ParticlesReported = false;                ///< Logged first nonempty batch.
        bool ParticlesFailed = false;                  ///< Logged first unavailable pass.
        SparkTrails Trails;                            ///< Simulation history and persistent ribbon indices.
        graphics::Projection SparkProjection;          ///< Eye-space projection captured before callbacks.
        std::span<const black::SparkEmitter> Emitters; ///< Borrowed during the spark pass.
        bool SparksReported = false;                   ///< Logged first nonempty batch.
        bool SparksFailed = false;                     ///< Logged first unavailable pass.
        const black::GrassField* Field = nullptr;      ///< Borrowed only during a ground-cover pass.
        bool GroundReported = false;                   ///< First successful batch logged.
        bool GroundFailed = false;                     ///< First unavailable pass logged.
        hooks::OwnedHookGroup Hooks;                   ///< List interception for this session.

        /// @param session Session supplying the recorder and title memory.
        /// @param composition Shared scene.
        /// @param shaders Offline program directory.
        State(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders) :
            Recorder(*session.Renderer),
            Composition(composition),
            Meshes(Recorder, Watch),
            Images(Recorder, Watch),
            Interface(Recorder, Images),
            Programs(Recorder, shaders, composition.GetMeshPrograms()),
            Geometry(Recorder, composition, Images, Meshes, Programs, Fog),
            Dome(Recorder),
            Impacts(Recorder),
            Windows(Recorder, Watch),
            Beams(Recorder),
            Blur(Recorder),
            Glow(Recorder),
            Schedule(composition.GetFilters()),
            Sprites(Recorder),
            Trails(Recorder),
            Hooks(*session.Runner.Machine)
        {
            if (session.Options.WriteTracking)
                Watch.Attach(*session.Runner.Machine);
        }

        /// @param code Executable containing the inlined interface submissions.
        void BindInterfaceEnds(const game::CodeSearch& code)
        {
            // These nonempty branches inline Batch2D::Flush immediately before Draw2D::End.
            // The native End already consumes the complete queue under the recording lock.
            // Resume on the call so every end hook observes the same batch and state.
            constexpr std::string_view Flush = "F6 05 ? ? ? ? 10 75 11 B9 08 00 00 00 BE ? ? ? ? BF ? ? ? ? F3 A5 6A 08 BA ? ? ? ? B9 BE 00 00 00 E8";
            constexpr std::array Sites = {
                game::CodeSite{ 0x000DA92B, Flush }, game::CodeSite{ 0x000DA986, "E8 ? ? ? ? 89 1D ? ? ? ? E8 ? ? ? ? 8B 4C 24 30" },
                game::CodeSite{ 0x0020A06C, Flush }, game::CodeSite{ 0x0020A0C1, "E8 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 E8 ? ? ? ? 8B 0D" },
                game::CodeSite{ 0x0020B30E, Flush }, game::CodeSite{ 0x0020B363, "E8 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 E8 ? ? ? ? 5F 5E 5B" }
            };
            if (!game::Present(code, "inline interface batches", Sites))
                return;
            for (std::size_t i = 0; i < Sites.size(); i += 2)
                Hooks.HookInstruction(Sites[i].Address, [resume = Sites[i + 1].Address](bjit::hook::InstructionContext& context)
                {
                    context.ContinueAt(resume);
                });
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
                    DrawTint(surface, *display, size, *tint);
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

        /// @param surface Admitted picture with scene colour available for filtering.
        /// @param display Current camera.
        /// @param size Scene attachment dimensions.
        /// @param tint Updated environment and transient colours.
        void DrawTint(render::FrameSurface& surface, const black::Display& display, render::Extent size, const black::ScreenTint& tint)
        {
            Picture = &surface;
            Tint = &tint;
            EffectView(display, graphics::ScreenTint, size, TintFailed);
            Tint = nullptr;
            Picture = nullptr;
        }

        /// @param frame Admitted picture. Meshes and images share the same recording lifetime.
        void Advance(std::uint64_t frame)
        {
            if (frame == LastPicture)
                return;
            if (LastPicture && frame - *LastPicture > 1)
            {
                Reflected = {};
                Glow.Reset();
            }
            LastPicture = frame;
            Meshes.EndFrame();
            Images.EndFrame();
        }

        /// Submit the ready part of the scene before the title changes its inputs.
        /// @param input Current simulation boundary.
        /// @param surface Admitted native picture.
        /// @param display Live main camera and visible lists.
        /// @param effects Level effects and first-person lighting.
        void RecordScene(SceneSchedule::Input input, render::FrameSurface& surface, const black::Display& display, const black::SceneEffects& effects)
        {
            const auto size = surface.Begin();
            if (!size.Width)
                return;
            const auto frame = surface.GetPictureIndex();
            auto& filters = Composition.GetFilters();
            if (input == SceneSchedule::MainCamera)
            {
                Advance(frame);
                if (!filters.IsEmpty())
                    filters.Begin(size);
            }
            for (auto id : Schedule.Get(Focused, input))
            {
                switch (id.Value)
                {
                case graphics::Sky.Value: {
                    // USA 0x1EE8E7 and 0x1EE90A use the same unit RGB triple.
                    constexpr std::array White = { 1.f, 1.f, 1.f };
                    DrawSky(display, id, size, White);
                    break;
                }
                case graphics::Viewmodel.Value:
                    if (!Visible || Visible())
                        Geometry.RenderView(frame, size, display, id, static_cast<std::int8_t>(effects.Quad.Flash.Stage) < 3);
                    break;
                case graphics::Decals.Value: {
                    // USA 0x1EEA41 passes the selected camera to the decal range test at 0x15AD9D.
                    const auto camera = display.ParticleCamera.As<const black::GameCamera>();
                    Impacts.Begin(display.View.Position, camera ? camera->DistanceScale : 0.f);
                    Impacts.CollectWorld(effects.Impacts);
                    Impacts.CollectProps(effects.Impacts);
                    Impacts.CollectParts(effects.Impacts);
                    if (black::DecalList::Atlas)
                        Programs.Decals.Textures[0] = Images.Bind(*black::DecalList::Atlas);
                    EffectView(display, id, size, DecalsFailed);
                    break;
                }
                case graphics::Casings.Value:
                    if (const auto* world = black::World::Get())
                        Geometry.RenderCasings(surface, display, effects.Casings, GPointer<const black::DrawLighting>::Of(&world->Local.Lighting));
                    break;
                case graphics::ScreenTint.Value:
                    DrawTint(surface, display, size, display.Tint);
                    break;
                case SceneSchedule::Interface.Value:
                    surface.BeginInterface();
                    break;
                case graphics::World.Value:
                case graphics::Characters.Value:
                case graphics::Translucent.Value:
                case graphics::LateWorld.Value:
                    Geometry.RenderView(frame, size, display, id);
                    break;
                default:
                    filters.Apply(id, surface);
                    break;
                }
            }
        }

        /// @param display Active camera.
        /// @param id Main or reflected sky.
        /// @param size Current target extent.
        /// @param tint Camera-specific sky colour.
        void DrawSky(const black::Display& display, Identifier id, render::Extent size, const std::array<float, 3>& tint)
        {
            Dome.Prepare(tint);
            if (black::Sky::Planar && black::Sky::Gradient && black::Sky::Clouds && black::Sky::Overcast)
            {
                SelectSky(tint);
                EffectView(display, id, size, SkyFailed);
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
            for (auto id : Schedule.Get(Focused, SceneSchedule::Reflection))
            {
                if (id == graphics::ReflectedSky)
                    DrawSky(display, id, size, tint);
                else if (id == graphics::SecondaryParticles)
                    EffectView(display, id, size, ParticlesFailed);
                else if (id == SceneSchedule::ResolveReflection)
                    Reflected = Glow.ResolveReflection(surface);
                else
                    Geometry.RenderView(surface.GetPictureIndex(), size, display, id);
            }
        }

        /// @param tint Camera-specific sky modulation.
        void SelectSky(const std::array<float, 3>& tint)
        {
            const bool planar = *black::Sky::Planar != 0;
            Dome.Select(tint, planar);
            Programs.Sky.Textures[0] = Images.Bind(*black::Sky::Gradient, 0);
            Programs.Sky.Textures[1] = Images.Bind(planar ? *black::Sky::Overcast : *black::Sky::Clouds);
        }

        /// @param device Frame recorder synchronized with presentation.
        /// @param scheduled Both sky calls are inside verified drawing regions.
        /// @return Whether the dome and its texture initialization are available.
        bool BindSky(host::d3d::Direct3D& device, bool scheduled)
        {
            using black::Sky;
            if (!Sky::Gradient || !Sky::Clouds || !Sky::Overcast || !Sky::Planar || !Sky::Initialize)
                return false;
            if (!scheduled)
            {
                if (!Sky::Draw || !Sky::Prepare)
                    return false;
                if (!Hooks.HookFunction(Sky::Prepare, [this, &device](auto&, GPointer<const std::array<float, 3>> tint)
                {
                    device.RecordFrame([&](auto&)
                    {
                        Dome.Prepare(*tint);
                    });
                }))
                    return false;
                if (!Hooks.HookFunction(Sky::Draw, [this, &device](auto&, GPointer<const std::array<float, 3>> tint)
                {
                    const auto* display = black::Display::Get();
                    if (!display)
                        return;
                    device.RecordFrame([&](auto& surface)
                    {
                        const auto size = surface.Begin();
                        if (!size.Width)
                            return;
                        SelectSky(*tint);
                        EffectView(*display, graphics::Sky, size, SkyFailed);
                    });
                }))
                    return false;
            }
            return Hooks.HookFunction(Sky::Initialize, [](auto&)
            {
                *Sky::Gradient = nullptr;
                *Sky::Clouds = nullptr;
                *Sky::Overcast = nullptr;
            });
        }

        /// Install both drawing regions as a unit. BLACK retains the mirror transform, camera restore,
        /// animation clock and environment update between them.
        /// @param session Host providing the executable and recorder.
        /// @return Whether both secondary drawing regions were replaced.
        bool BindWater(host::Context& session)
        {
            constexpr game::CodeSite Reflection = { 0x0017903F, "8B FB E8 ? ? ? ? 85 DB 74 21 8D 4B 28 51 8D 53 10 52" };
            constexpr game::CodeSite Restore = { 0x0017941F, "A1 ? ? ? ? 8B 3D ? ? ? ? 05 40 07 00 00 81 C7 50 D4 00 00" };
            constexpr game::CodeSite Plane = { 0x00177848, "A1 ? ? ? ? 33 DB 3B C3 A1 ? ? ? ? BF 01 00 00 00" };
            constexpr game::CodeSite Done = { 0x00177BE0, "5F 5E 5B 8B E5 5D C2 04 00" };
            constexpr std::array Sites = { Reflection, Restore, Plane, Done };
            if (!game::Present(game::CodeSearch(*session.Runner.Machine), "water rendering", Sites))
                return false;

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
                        Programs.Water.Textures[0].Target = Reflected;
                        Programs.Water.Textures[1] = Images.Bind(image);
                        for (auto id : Schedule.Get(Focused, SceneSchedule::RestoredCamera))
                            EffectView(*display, id, size, WaterFailed);
                        PlaneMeshes = nullptr;
                        Reflected = {};
                    });
                }
                context.ContinueAt(resume);
            });
            return true;
        }

        /// @param view Restored scene camera, after the reflected view has finished.
        void RecordWater(const graphics::View& view)
        {
            if (!PlaneMeshes || PlaneMeshes->Count <= 0 || static_cast<std::size_t>(PlaneMeshes->Count) > PlaneMeshes->Meshes.size() ||
                !Programs.Water.Pipeline.VertexShader || !Programs.Water.Pipeline.FragmentShader || !Programs.Water.Textures[0].Target)
                return;

            struct Parameters
            {
                graphics::LinearFog Fog;    ///< Main view fog.
                std::array<float, 2> Pixel; ///< Reciprocal main extent.
                std::uint32_t Animated;     ///< A caustic image was selected.
            };

            const Parameters parameters = { view.Fog, { 1.f / view.Size.Width, 1.f / view.Size.Height }, bool(Programs.Water.Textures[1].Texture) };
            auto call = Programs.Water;
            call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
            call.VertexUniforms = { std::as_bytes(std::span(&view.Clip, 1)) };
            call.FragmentUniforms = { std::as_bytes(std::span(&parameters, 1)) };
            std::size_t submitted = 0;
            for (const auto mesh : std::span(PlaneMeshes->Meshes).first(PlaneMeshes->Count))
            {
                if (mesh && mesh->Stride == sizeof(black::SurfaceVertex))
                    submitted += Meshes.Record(*mesh, call);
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
        /// @param producer Title producer excluded when testing optional output demand.
        void RecordEffects(render::FrameSurface& surface, const black::Display& display, const black::SceneEffects& effects, const graphics::Producer& producer)
        {
            const auto full = surface.Begin();
            if (!full.Width)
                return;
            auto extent = full;
            bool glowActive = false;
            bool cut = false;
            for (auto id : Schedule.Get(Focused, SceneSchedule::Effects))
            {
                switch (id.Value)
                {
                case graphics::Glass.Value:
                    Panes = &effects.Windows;
                    EffectView(display, id, full, GlassFailed);
                    Panes = nullptr;
                    break;
                case graphics::Sparks.Value:
                    SparkProjection = display.View.ViewToClip;
                    if (effects.Sparks.Emitters)
                        Emitters = { effects.Sparks.Emitters.Get(), effects.Sparks.Count };
                    EffectView(display, id, full, SparksFailed);
                    Emitters = {};
                    break;
                case graphics::Tracers.Value:
                    Shots = &effects.Streaks;
                    EffectView(display, id, full, TracersFailed);
                    Shots = nullptr;
                    break;
                case graphics::LightVolumes.Value: {
                    const auto emission = Glow.Begin(surface);
                    glowActive = emission.Width != 0;
                    if (glowActive)
                        extent = emission;
                    else if (!GlowFailed)
                    {
                        Logger::Warn("graphics: glow unavailable, drawing emissions at scene resolution");
                        GlowFailed = true;
                    }
                    const bool gap = Geometry.RenderVolumes(surface.GetPictureIndex(), extent, display);
                    // Independent effects calls also invalidate history when the screen mode changes.
                    const bool deferred = effects.IsViewmodelDeferred();
                    cut = Deferred != deferred || gap;
                    Deferred = deferred;
                    break;
                }
                case graphics::ParticleHalo.Value:
                    if (black::ParticleQueues::Current->Counts[2] > 0 || Composition.HasOtherProducer(id, producer))
                    {
                        const auto halo = glowActive ? Glow.BeginHalo() : extent;
                        EffectView(display, id, halo.Width ? halo : extent, ParticlesFailed);
                    }
                    break;
                case SceneSchedule::ResolveGlow.Value:
                    if (glowActive)
                        extent = Glow.Resolve(surface, cut);
                    break;
                case SceneSchedule::CompositeGlow.Value:
                    if (glowActive)
                    {
                        // USA 0x1772EC excludes normal rendering and mode four from the full-scene blur.
                        const bool blur = effects.ScreenEffect != 0 && effects.ScreenEffect != 4;
                        Glow.Composite(surface, blur ? effects.Blend : 0.f);
                    }
                    break;
                case graphics::ParticleGlow.Value:
                case graphics::Particles.Value:
                    EffectView(display, id, extent, ParticlesFailed);
                    break;
                default:
                    Composition.GetFilters().Apply(id, surface);
                    break;
                }
            }
        }

        /// @param device Frame recorder synchronized with presentation.
        /// @param producer Registered title producer.
        /// @param mirrored The secondary schedule consumes its own particle queues.
        /// @return Whether the main and secondary scene particle entry points were bound.
        bool BindEffects(host::d3d::Direct3D& device, const graphics::Producer& producer, bool mirrored)
        {
            using List = black::ParticleQueues;
            if ((!mirrored && !List::Draw) || !List::Current || !List::Time || !black::SceneEffects::Draw || !black::CameraBlur::Update)
                return false;
            // USA 0x178CCB is covered by SceneEffects::Draw. Only an independent mirror needs 0x179370.
            if (!mirrored && !Hooks.HookFunction(List::Draw, [this, &device](auto&, std::uint32_t mode)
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
            }))
                return false;
            return Hooks.HookFunction(black::SceneEffects::Draw, [this, &device, &producer](auto&, GPointer<black::SceneEffects> effects)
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
                    RecordEffects(surface, *display, *effects, producer);
                });
                TracerBatch::Consume(effects->Streaks);
                ParticleBatch::Consume(*List::Current, false);
                // These independent effects run after the glow. Their camera update must also run on skipped frames.
                auto& blur = effects->Blur;
                black::CameraBlur::Update(GPointer<black::CameraBlur>::Of(&blur));
                const bool filter = blur.Intensity > CameraFilter::Threshold && display->ViewportHeight;
                const bool flash = effects->Quad.Flash.Stage < 3 || Composition.HasOtherProducer(graphics::MuzzleFlash, producer);
                if (filter || flash || !Composition.GetFilters().IsEmpty())
                    device.RecordFrame([&](auto& surface)
                    {
                        for (auto id : Schedule.Get(Focused, SceneSchedule::CameraMotion))
                        {
                            if (id != SceneSchedule::CameraBlur && id != graphics::MuzzleFlash)
                                Composition.GetFilters().Apply(id, surface);
                            if (id == SceneSchedule::CameraBlur && filter)
                            {
                                const auto& viewport = display->View.Viewport;
                                const float height = static_cast<float>(display->ViewportHeight);
                                Blur.Record(surface, blur.Projection, blur.Intensity, { viewport[1] / height, viewport[3] / height });
                            }
                            if (id == graphics::MuzzleFlash && flash)
                            {
                                const auto size = surface.Begin();
                                if (!size.Width)
                                    return;
                                Flash = &effects->Quad.Flash;
                                EffectView(*display, id, size, FlashFailed);
                                Flash = nullptr;
                            }
                        }
                    });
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
                    Geometry.SetReflectionMap(map);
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
        /// @param scheduled The scene driver consumes the three groups together.
        /// @return Whether all three consecutive groups can share one submission.
        bool BindDecals(host::d3d::Direct3D& device, bool scheduled)
        {
            using black::DecalList;
            if (!DecalList::Initialize || !DecalList::TextureName || !DecalList::Atlas || !black::Resources::FindTexture)
                return false;

            // USA 0x164850 also prefills 512 temporary quad vertices. Only the atlas survives in this path.
            if (!Hooks.HookFunction(DecalList::Initialize, [](auto&)
            {
                const auto resources = black::Resources::Get();
                *DecalList::Atlas = resources ? black::Resources::FindTexture(resources, DecalList::TextureName.GetPointer()).As<const black::DrawTexture>() : nullptr;
                return true;
            }))
                return false;
            if (scheduled)
                return true;
            if (!DecalList::Begin || !DecalList::World || !DecalList::Props || !DecalList::Parts)
                return false;
            return Hooks.HookFunction(DecalList::Begin, [this](auto&, GPointer<const black::GameCamera> camera)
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
                    Programs.Decals.Textures[0] = Images.Bind(*DecalList::Atlas);
                    EffectView(*display, graphics::Decals, size, DecalsFailed);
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

        /// @param view Camera for the active ground-cover pass.
        void RecordGround(const graphics::View& view)
        {
            if (!Field || !Field->Definition || !Field->Material || !Programs.Ground.Pipeline.VertexShader || !Programs.Ground.Pipeline.FragmentShader)
                return;
            Programs.Ground.Textures[0] = Images.Bind(Field->Material->Base);
            if (!Programs.Ground.Textures[0].Texture)
                return;
            const auto submitted = Meshes.RecordGround(*Field, view, *black::GrassField::Brightness, Programs.Ground);
            if (submitted && !GroundReported)
            {
                Logger::Info("graphics: ground cover submitted {} patches in one batch", submitted);
                GroundReported = true;
            }
        }
    };

    SceneRenderer::SceneRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders) :
        state(std::make_unique<State>(session, composition, shaders))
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
        else
            data.BindInterfaceEnds(game::CodeSearch(*session.Runner.Machine));
        data.Blur.SetShaders(vertex("CameraBlur.vert.spv"), fragment("CameraReduce.frag.spv"), fragment("CameraComposite.frag.spv"));
        data.Glow.SetShaders(fragment("GlowBlur.frag.spv"), fragment("GlowScale.frag.spv"), fragment("GlowSharp.frag.spv"));
        const bool mirrored = data.BindWater(session);
        const bool scheduled = InstallSceneDriver(session, data.Hooks, [this, device = session.Direct3D](SceneSchedule::Input input, black::Display& display, const black::SceneEffects& effects)
        {
            const auto* environment = black::FogSettings::Get();
            if (input == SceneSchedule::Foreground && environment)
                TintFilter::Update(display.Tint, environment->Tint);
            device->RecordFrame([&](auto& surface)
            {
                if (input == SceneSchedule::MainCamera)
                {
                    state->Focused = effects.IsViewmodelDeferred();
                    auto& filters = state->Composition.GetFilters();
                    surface.SetFilterVelocity(!filters.IsEmpty() && filters.Admit(surface.GetPictureIndex(), state->Focused));
                    state->Fog = environment ? SceneFog(environment->Distance, environment->Color, environment->Density) : graphics::LinearFog{};
                }
                state->RecordScene(input, surface, display, effects);
            });
        });
        // The main, reflected and glow schedules cover all reachable list calls when installed.
        const bool effectsBound = data.BindEffects(*session.Direct3D, *this, mirrored);
        if (!effectsBound)
            Logger::Warn("graphics: scene effects unavailable");
        if ((!scheduled || !mirrored || !effectsBound) && !state->Hooks.HookFunction(black::DrawList::Draw, [this, device = session.Direct3D](auto&, GPointer<black::DrawList> list)
        {
            const auto* display = black::Display::Get();
            if (!display || !list)
                return;
            device->RecordFrame([&](auto& surface)
            {
                if (!surface.Begin().Width)
                    return;
                state->Advance(surface.GetPictureIndex());
                if (list.Get() != &display->Viewmodel || !state->Visible || state->Visible())
                    state->Geometry.RenderList(surface, *display, *list);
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
                    for (auto id : state->Schedule.Get(state->Focused, SceneSchedule::Grass))
                        state->EffectView(*display, id, size, state->GroundFailed);
                    state->Field = nullptr;
                });
            }
            field->VisibleCount = 0;
        }) ||
            !data.Hooks.HookFunction(black::UnitGrass::Draw, [](auto&, GPointer<black::UnitGrass> unit)
        {
            black::UnitGrass::Collect(unit);
        }))
            Logger::Warn("graphics: ground cover routines unavailable");
        if (!data.BindSky(*session.Direct3D, scheduled && mirrored))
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
                state->Programs.Shadows.Textures[0] = image ? state->Images.Bind(image) : render::TextureBinding{};
                for (auto id : state->Schedule.Get(state->Focused, SceneSchedule::Contacts))
                    state->EffectView(*display, id, size, state->ShadowsFailed);
            });
        }) ||
            !data.Hooks.HookFunction(ShadowList::Visit, [this](auto&, GPointer<const black::ShadowReceiver> face, GPointer<const black::Shadow> shadow)
        {
            if (face && shadow)
                state->Receivers.Add(*shadow, *face);
            return true;
        }))
            Logger::Warn("graphics: contact shadow routines unavailable");
        if (!data.BindDecals(*session.Direct3D, scheduled))
            Logger::Warn("graphics: impact decal routines unavailable");
        if (!scheduled && (!black::CasingList::Draw || !data.Hooks.HookFunction(black::CasingList::Draw, [this, device = session.Direct3D](auto&, GPointer<const black::CasingList> pool)
        {
            const auto* display = black::Display::Get();
            const auto* world = black::World::Get();
            if (!pool || !world || !display)
                return;
            device->RecordFrame([&](auto& surface)
            {
                state->Geometry.RenderCasings(surface, *display, *pool, GPointer<const black::DrawLighting>::Of(&world->Local.Lighting));
            });
        })))
            Logger::Warn("graphics: casing pool unavailable");
        if (!data.BindWeaponEffects(*session.Direct3D))
            Logger::Warn("graphics: weapon effect initialization unavailable");
        if (!data.BindTracers())
            Logger::Warn("graphics: tracer routines unavailable");
        if (!scheduled && !data.BindTint(*session.Direct3D))
            Logger::Warn("graphics: tint routine unavailable");
        constexpr std::array Views = { graphics::Water, graphics::ReflectedSky, graphics::MuzzleFlash, graphics::ScreenTint, graphics::ParticleGlow, graphics::ParticleHalo, graphics::Particles, graphics::SecondaryParticles, graphics::Glass, graphics::Tracers, graphics::Decals, graphics::ContactShadows, graphics::Sky, graphics::Sparks, graphics::GroundCover };
        static_assert(std::ranges::all_of(Views, [](Identifier id)
        {
            return id.Value != 0;
        }));
        if (!composition.Attach(*this, 0, Views))
            Logger::Error("graphics: scene registration failed");
    }

    void SceneRenderer::SetViewmodelVisibility(std::function<bool()> visible)
    {
        state->Visible = std::move(visible);
    }

    void SceneRenderer::SetGlowStyle(GlowStyle style) noexcept
    {
        state->Glow.SetStyle(style);
    }

    MaterialImages& SceneRenderer::GetImages() noexcept
    {
        return state->Images;
    }

    SceneRenderer::~SceneRenderer()
    {
        state->Composition.Detach(*this);
    }

    void SceneRenderer::Prepare(graphics::Provider&, const graphics::View&)
    {
    }

    void SceneRenderer::Record(graphics::Provider&, const graphics::View& view)
    {
        auto& data = *state;
        if (view.ID == graphics::MuzzleFlash.Value)
        {
            const auto* world = black::World::Get();
            if (data.Flash && world)
                RecordMuzzleFlash(data.Recorder, data.Images, *data.Flash, world->Local, view, data.Programs.Muzzle);
            return;
        }
        if (view.ID == graphics::ScreenTint.Value)
        {
            if (data.Picture && data.Tint && !TintFilter::Record(*data.Picture, data.Programs.TintShader, *data.Tint) && !data.TintFailed)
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
            const auto count = data.Sprites.RecordList(data.Images, *List::Current, index, *List::Time, *display->ParticleCamera, display->View.WorldToView, view, data.Programs.Particles);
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
            const auto count = data.Windows.Record(data.Images, *data.Panes, camera.Position, { -camera.WorldToView[0], -camera.WorldToView[8] }, view, data.Programs.Glass);
            if (count && !data.GlassReported)
            {
                Logger::Info("graphics: {} glass surfaces submitted", count);
                data.GlassReported = true;
            }
            return;
        }
        if (view.ID == graphics::Tracers.Value)
        {
            const auto count = data.Shots ? data.Beams.Record(data.Images, *data.Shots, view, data.Programs.Tracers) : 0;
            if (count && !data.TracersReported)
            {
                Logger::Info("graphics: {} projectile beams submitted", count);
                data.TracersReported = true;
            }
            return;
        }
        if (view.ID == graphics::Decals.Value)
        {
            const auto count = data.Impacts.Record(view, data.Programs.Decals);
            if (count && !data.DecalsReported)
            {
                Logger::Info("graphics: {} impact decals submitted", count);
                data.DecalsReported = true;
            }
            return;
        }
        if (view.ID == graphics::ContactShadows.Value)
        {
            const auto count = data.Receivers.Record(data.Recorder, view, data.Programs.Shadows);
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
            if (data.Dome.Record(view, data.Programs.Sky) && !data.SkyReported)
            {
                Logger::Info("graphics: sky dome submitted");
                data.SkyReported = true;
            }
            return;
        }
        if (view.ID == graphics::Sparks.Value)
        {
            const auto count = data.Trails.Record(data.Images, view, data.SparkProjection, data.Emitters, data.Programs.Sparks);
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
    }
}
