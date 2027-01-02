#include <foundry/display/MeshRenderer.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/MeshCache.hpp>
#include <foundry/display/ScenePrograms.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>
#include <foundry/display/Surface.hpp>
#include <foundry/host/support/ContentHash.hpp>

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

        /// Shared skin lighting and vertex-colour fragment inputs.
        struct CharacterParameters
        {
            graphics::LinearFog Fog;     ///< Same prefix as the vertex-colour fragment material.
            std::array<float, 4> Cutoff; ///< Alpha threshold in the first component.
            SurfaceLighting Lighting;    ///< Transformed before interpolation by the skin vertex shader.
        };

        static_assert(offsetof(CharacterParameters, Cutoff) == 32 && offsetof(CharacterParameters, Lighting) == 48);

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

    /// Resident list state and camera data borrowed for one composition.
    struct MeshRenderer::State
    {
        render::Renderer& Recorder;                                                     ///< Device for frame tracking.
        graphics::Composition& Composition;                                             ///< Shared producer ordering.
        MaterialImages& Images;                                                         ///< Scene texture residency.
        MeshCache& Meshes;                                                              ///< Scene geometry residency.
        ScenePrograms& Programs;                                                        ///< Mesh draw templates.
        const graphics::LinearFog& Fog;                                                 ///< Camera atmosphere selected by the title.
        GPointer<const black::DrawTexture> ReflectionMap;                               ///< Arena-owned map selected at weapon effect initialization.
        std::array<std::array<float, 4>, 3> ReflectionBasis;                            ///< Unmirrored camera axes for rigid reflections.
        std::array<float, 3> Eye = {};                                                  ///< World-space camera captured with the active draw list.
        std::array<graphics::Affine, std::numeric_limits<std::int8_t>::max()> Matrices; ///< Reused scratch space for one signed-byte joint count.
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
        bool Illuminated = false;                                          ///< Muzzle lighting of the current first-person view.
        bool Local = false;                                                ///< Whether the common transform is folded into the camera.

        /// @param recorder Device for frame tracking.
        /// @param composition Shared scene.
        /// @param images Texture residency.
        /// @param meshes Geometry residency.
        /// @param programs Draw templates.
        /// @param fog Current atmosphere.
        State(render::Renderer& recorder, graphics::Composition& composition, MaterialImages& images, MeshCache& meshes, ScenePrograms& programs, const graphics::LinearFog& fog) :
            Recorder(recorder),
            Composition(composition),
            Images(images),
            Meshes(meshes),
            Programs(programs),
            Fog(fog)
        {
        }

        /// @param kind Rigid material type.
        /// @return Matching draw template or null for an unsupported program.
        render::DrawCall* RigidProgram(std::uint8_t kind) noexcept
        {
            switch (kind)
            {
            case 0:
            case 15: // USA 0x171290 selects the same shaders and texture layout as 0x1712F0.
                return &Programs.Color;
            case 1:
                return &Programs.World;
            case 2:
                return &Programs.Surface;
            case 4:
                return &Programs.Reflective;
            case 8:
                return &Programs.Gloss;
            case 10:
                return &Programs.Volume;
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

        /// @param frame Admitted picture index.
        /// @param size Active raster extent.
        /// @param display Active camera and visible lists.
        /// @param list Title entries for this pass.
        /// @param layer Persistent view state.
        /// @param illuminated First-person muzzle lighting.
        void Render(std::uint64_t frame, render::Extent size, const black::Display& display, const black::DrawList& list, Layer& layer, bool illuminated = false)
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
            Illuminated = illuminated;
            Active = &layer;
            const auto result = Composition.Render(view);
            Active = nullptr;
            Entries = {};
            Pending.clear();
            if (Cleaned != frame)
            {
                Cleaned = frame;
                Images.EndFrame();
                Meshes.EndFrame();
            }
            if (!result && !layer.Failed)
            {
                Logger::Warn("graphics: scene unavailable ({})", static_cast<unsigned>(result.error()));
                layer.Failed = true;
            }
        }
    };

    MeshRenderer::MeshRenderer(host::render::Renderer& recorder, graphics::Composition& composition, MaterialImages& images, MeshCache& meshes, ScenePrograms& programs, const graphics::LinearFog& fog) :
        state(std::make_unique<State>(recorder, composition, images, meshes, programs, fog))
    {
        std::array<Identifier, std::tuple_size_v<decltype(state->Lists)> + 2> views;
        auto end = std::ranges::transform(state->Lists, views.begin(), &Layer::ID).out;
        *end++ = state->Volumes.ID;
        *end = state->Cartridges.ID;
        if (!composition.Attach(*this, 0, views))
            Logger::Error("graphics: mesh registration failed");
    }

    MeshRenderer::~MeshRenderer()
    {
        state->Composition.Detach(*this);
    }

    void MeshRenderer::SetReflectionMap(GPointer<const black::DrawTexture> image)
    {
        state->ReflectionMap = image;
    }

    void MeshRenderer::RenderView(std::uint64_t frame, host::render::Extent size, const black::Display& display, Identifier view, bool illuminated)
    {
        const auto layer = std::ranges::find(state->Lists, view, &Layer::ID);
        if (layer == state->Lists.end())
            return;
        const auto index = static_cast<std::size_t>(layer - state->Lists.begin());
        const auto& extra = view == graphics::Viewmodel ? display.Viewmodel : display.LateWorld;
        const auto& list = index < display.SceneLists.size() ? display.SceneLists[index] : extra;
        if (!list.Count && layer->Transforms.empty() && layer->Actors.empty() && !state->Composition.HasOtherProducer(view, *this))
            return;
        state->Render(frame, size, display, list, *layer, illuminated);
    }

    void MeshRenderer::RenderList(host::render::FrameSurface& surface, const black::Display& display, const black::DrawList& list)
    {
        if (list.Index >= state->Lists.size())
        {
            Logger::Warn("graphics: invalid display list {}", list.Index);
            return;
        }
        auto& layer = state->Lists[list.Index];
        if (!list.Count && layer.Transforms.empty() && layer.Actors.empty() && !state->Composition.HasOtherProducer(layer.ID, *this))
            return;
        state->Render(surface.GetPictureIndex(), surface.Begin(), display, list, layer, black::EffectQuad::Illuminated && *black::EffectQuad::Illuminated);
    }

    void MeshRenderer::RenderCasings(host::render::FrameSurface& surface, const black::Display& display, const black::CasingList& pool, GPointer<const black::DrawLighting> lighting)
    {
        CollectCasings(state->Cases, pool, lighting);
        if (!state->Cases.empty() || !state->Cartridges.Transforms.empty() || state->Composition.HasOtherProducer(graphics::Casings, *this))
            state->Render(surface.GetPictureIndex(), surface.Begin(), display, {}, state->Cartridges);
        state->Cases.clear();
    }

    void MeshRenderer::RenderSecondary(std::uint64_t frame, host::render::Extent size, const black::Display& display)
    {
        state->Render(frame, size, display, display.SceneLists[3], state->Lists[3]);
        state->Render(frame, size, display, display.SceneLists[4], state->Lists[4]);
    }

    bool MeshRenderer::RenderVolumes(std::uint64_t frame, host::render::Extent size, const black::Display& display)
    {
        const bool cut = frame != state->Volumes.LastFrame + 1;
        state->Render(frame, size, display, display.SceneLists[3], state->Volumes);
        return cut;
    }

    void MeshRenderer::Prepare(graphics::Provider& owner, const graphics::View& view)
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
        std::size_t used = 0;
        for (std::size_t i = 0; i < data.Entries.size(); ++i)
        {
            const auto index = layer.Order.empty() ? i : static_cast<std::size_t>(layer.Order[i].Index);
            if (index >= data.Entries.size())
                continue;
            const auto& entry = data.Entries[index];
            if (!entry.Mesh || !entry.Transform || !entry.Material)
                continue;
            const auto kind = entry.Material->Kind;
            if (kind != 5 && kind != 7)
                continue;
            auto& draw = kind == 5 ? data.Programs.Character : data.Programs.WeaponDraw;
            if (!draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader)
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

    void MeshRenderer::Record(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        if (!data.Active || data.Active->ID.Value != view.ID)
            return;
        auto& layer = *data.Active;
        constexpr std::array Unit = { 1.f, 1.f, 1.f, 1.f };
        const auto& gain = black::Display::LightingGain ? *black::Display::LightingGain : Unit;
        VolumeParameters volume;
        LitParameters lit = { view.Fog, {} };
        CharacterParameters character = { view.Fog, {}, {} };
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
        std::size_t batches = 0;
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
                    reflection.Lighting = WeaponLight(light, transform, data.Illuminated);
                }
                else
                {
                    reflection.Basis = data.ReflectionBasis;
                    reflection.Lighting = light;
                }
                draw.FragmentUniforms = { std::as_bytes(std::span(&reflection, 1)) };
            }
            else if (material.Kind == 5)
            {
                // USA 0x173257 copies the mesh frame before 0x16F38F rotates its light.
                // 0x16F394 applies the same firing override as the reflective skin material.
                const auto light = SurfaceLight(material, item.Entry.Auxiliary.Get(), gain);
                character.Lighting = data.Illuminated ? WeaponLight(light, *item.Entry.Transform, true) : SkinLight(light, *item.Entry.Transform);
                character.Cutoff[0] = light.Tint[3];
                draw.FragmentUniforms = { std::as_bytes(std::span(&character, 1)) };
            }
            else if (material.Kind == 2)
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
            const auto count = data.Meshes.Record(owner, item.Object, *item.Entry.Mesh, draw);
            submitted += count;
            batches += count != 0;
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
                Logger::Info("graphics: {} submitted {} strips in {} mesh submissions ({} meshes, {} transforms)", layer.ID == graphics::World ? "opaque world" : "translucent world", submitted, batches, data.Pending.size(), layer.Transforms.size());
            else
                Logger::Info("graphics: {} scene submitted {} strips (distinct palettes = {})", layer.ID == graphics::Characters ? "character" : "first-person", submitted, layer.Actors.size());
            layer.Reported = true;
        }
    }
}
