#include <foundry/display/SceneRenderer.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>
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
            std::uint64_t Frame = 0; ///< Most recent use by either view.
            Stream Indices;          ///< Original 16-bit elements.
            Stream Vertices;         ///< Original packed vertices without the unused prefix.
            std::uint16_t First = 0; ///< Smallest referenced vertex.
            std::uint16_t Last = 0;  ///< Largest referenced vertex.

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
            bjit::guest::Address Skeleton;  ///< Animated transforms.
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
            PoseKey Key = {};          ///< Sources of the current skin pose.
            graphics::Instance Object; ///< Scene handle for all meshes sharing this pose.
        };

        /// One rigid transform reused by every strip sharing the title's matrix.
        struct Rigid
        {
            graphics::Instance Object; ///< Scene handle for this transform.
            std::uint64_t Frame = 0;   ///< Most recent use by the main camera.
        };

        /// A prepared draw with no borrowed references to the scene provider.
        struct Submission
        {
            render::TextureBinding Base;       ///< Base image for this mesh.
            const black::DrawMesh* Mesh;       ///< Borrowed until the end of the list hook.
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
        render::DrawCall Draw;                                                          ///< Pipeline and bindings reused for each strip.
        std::array<graphics::Affine, std::numeric_limits<std::int8_t>::max()> Matrices; ///< Reused scratch space for one signed-byte joint count.
        render::DrawCall World;                                                         ///< Pipeline for lightmapped world geometry.
        std::unordered_map<bjit::guest::Address, Geometry> Strips;                      ///< Geometry keyed by the strip record across resorting.
        std::unordered_map<bjit::guest::Address, Rigid> Transforms;                     ///< Shared world transforms.
        std::vector<black::DrawOrder> Order;                                            ///< Last sorted main list.
        std::uint64_t LastWorld = std::numeric_limits<std::uint64_t>::max();            ///< Last submitted world view.
        bool WorldReported = false;                                                     ///< First world submission logged.
        std::vector<Actor> Actors;                                                      ///< One entry per distinct palette.
        std::vector<Submission> Pending;                                                ///< Visible meshes and instance handles.
        std::span<const black::DrawEntry> Entries;                                      ///< Borrowed only during synchronous recording.
        bool Local = false;                                                             ///< Whether the common transform is folded into the camera.
        bool Reported = false;                                                          ///< First successful submission logged.
        bool Failed = false;                                                            ///< Scene failure already logged.
        std::uint64_t LastFrame = std::numeric_limits<std::uint64_t>::max();            ///< Avoid duplicate passes in the same frame.
        hooks::OwnedHookGroup Hooks;                                                    ///< List interception for this session.

        /// @param session Session supplying the recorder and title memory.
        /// @param composition Shared scene.
        State(host::Context& session, graphics::Composition& composition) :
            Recorder(*session.Renderer),
            Composition(composition),
            Images(Recorder, Watch),
            Hooks(*session.Runner.Machine)
        {
            if (session.Options.WriteTracking)
                Watch.Attach(*session.Runner.Machine);
        }

        /// Retire the remaining resident buffers and programs in command order.
        ~State()
        {
            for (const auto& [address, strip] : Strips)
                Release(strip);
            for (const auto* draw : { &Draw, &World })
            {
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

        /// @param owner World view provider.
        void PrepareWorld(graphics::Provider& owner)
        {
            if (!World.Pipeline.VertexShader || !World.Pipeline.FragmentShader)
                return;
            const auto frame = Recorder.GetFrameIndex();
            for (std::size_t i = 0; i < Entries.size(); ++i)
            {
                const auto index = Order.empty() ? i : static_cast<std::size_t>(Order[i].Index);
                if (index >= Entries.size())
                    continue;
                const auto& entry = Entries[index];
                if (!entry.Mesh || !entry.Transform || !entry.Material || entry.Material->Kind != 1)
                    continue;
                const auto& mesh = *entry.Mesh;
                if (mesh.Stride != sizeof(black::WorldVertex) || mesh.Count <= 0 || !Physical(mesh.Strips.GetAddress(), sizeof(black::DrawStrip) * mesh.Count))
                    continue;
                const auto& material = *reinterpret_cast<const black::WorldMaterial*>(entry.Material.Get());
                const auto base = Images.Bind(material.Base);
                const auto light = Images.Bind(material.Light);
                if (!base.Texture || !light.Texture)
                    continue;
                auto& rigid = Transforms[entry.Transform.GetAddress()];
                if (!rigid.Object.Generation || rigid.Frame != frame)
                {
                    const graphics::Pose pose = { SceneTransform(*entry.Transform), {} };
                    if (!rigid.Object.Generation)
                    {
                        const auto object = owner.Spawn(pose);
                        if (!object)
                            continue;
                        rigid.Object = *object;
                    }
                    else if (!owner.Update(rigid.Object, pose))
                        continue;
                    rigid.Frame = frame;
                }
                Pending.push_back({ base, &mesh, rigid.Object, light });
            }
            std::erase_if(Transforms, [&](const auto& item)
            {
                if (item.second.Object.Generation && item.second.Frame == frame)
                    return false;
                if (item.second.Object.Generation)
                    static_cast<void>(owner.Destroy(item.second.Object));
                return true;
            });
        }

        /// Reuse the sorted indices while all keys still refer to the same entries.
        /// @param list Main scene list at USA 0x1EE94B.
        void Sort(const black::DrawList& list)
        {
            if (!list.Order || Entries.empty())
            {
                Order.clear();
                return;
            }
            const std::span keys(list.Order.Get(), Entries.size());
            if (Order.size() == keys.size() && std::ranges::all_of(Order, [&](const auto& sorted)
            {
                if (sorted.Index < 0 || static_cast<std::size_t>(sorted.Index) >= keys.size())
                    return false;
                const auto& key = keys[static_cast<std::size_t>(sorted.Index)];
                return key.Index == sorted.Index && key.Key == sorted.Key && key.Kind == sorted.Kind;
            }))
                return;
            Order.assign(keys.begin(), keys.end());
            // USA 0x156D80 orders supported material kinds first and then the unsigned sort key.
            std::ranges::sort(Order, {}, [](const auto& item)
            {
                return (std::uint32_t(item.Kind) << 16) | item.Key;
            });
        }

        /// @param surface Current frame.
        /// @param display Active camera and visible lists.
        /// @param world Whether this is the primary opaque list.
        void Render(render::FrameSurface& surface, const black::Display& display, bool world)
        {
            const auto frame = surface.GetSubmittedFrames();
            auto& last = world ? LastWorld : LastFrame;
            if (frame == last)
                return;
            const auto& list = world ? display.SceneLists.front() : display.Viewmodel;
            const auto size = surface.Begin();
            if (!size.Width || !size.Height)
                return;
            auto view = SceneView(display, world ? graphics::World.Value : graphics::Viewmodel.Value, size, frame != last + 1);
            last = frame;
            if (list.Entries && list.Count <= list.Capacity && (world || !list.Order))
                Entries = { list.Entries.Get(), list.Count };
            if (world)
                Sort(list);
            Local = !world && !Entries.empty() && Entries.front().Transform && std::ranges::all_of(Entries, [&](const auto& entry)
            {
                return entry.Transform.GetAddress() == Entries.front().Transform.GetAddress();
            });
            if (Local)
                view = view.RelativeTo(SceneTransform(*Entries.front().Transform));
            const auto result = Composition.Render(view, false);
            Entries = {};
            Pending.clear();
            if (world || LastWorld != frame)
            {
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
            if (!result && !Failed)
            {
                Logger::Warn("graphics: scene unavailable ({})", static_cast<unsigned>(result.error()));
                Failed = true;
            }
        }
    };

    SceneRenderer::SceneRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders) :
        state(std::make_unique<State>(session, composition))
    {
        auto& draw = state->Draw;
        auto& pipeline = draw.Pipeline;
        SetSkinLayout(pipeline);
        pipeline.VertexShader = graphics::LoadShader(state->Recorder, render::ShaderStage::Vertex, shaders / "Skin.vert.spv");
        pipeline.FragmentShader = graphics::LoadShader(state->Recorder, render::ShaderStage::Fragment, shaders / "Skin.frag.spv");
        if (!pipeline.VertexShader || !pipeline.FragmentShader)
            Logger::Warn("graphics: missing first-person shaders");
        pipeline.ColorFormat = render::Format::BGRA8;
        pipeline.DepthFormat = render::Format::Depth24Stencil8;
        pipeline.PrimitiveTopology = render::Topology::TriangleStrip;
        draw.State.DepthTest = true;
        draw.State.DepthWrite = true;
        auto& world = state->World;
        world.State = draw.State;
        auto& layout = world.Pipeline;
        layout.ColorFormat = pipeline.ColorFormat;
        layout.DepthFormat = pipeline.DepthFormat;
        layout.PrimitiveTopology = pipeline.PrimitiveTopology;
        layout.VertexShader = graphics::LoadShader(state->Recorder, render::ShaderStage::Vertex, shaders / "World.vert.spv");
        layout.FragmentShader = graphics::LoadShader(state->Recorder, render::ShaderStage::Fragment, shaders / "World.frag.spv");
        if (!layout.VertexShader || !layout.FragmentShader)
            Logger::Warn("graphics: missing world shaders");
        using black::WorldVertex;
        using render::VertexComponent;
        layout.BindingCount = 1;
        layout.Bindings[0].Stride = sizeof(WorldVertex);
        layout.AttributeCount = 3;
        layout.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(WorldVertex, Position) };
        layout.Attributes[1] = { 1, 0, { VertexComponent::Float32, 2 }, offsetof(WorldVertex, UV) };
        layout.Attributes[2] = { 2, 0, { VertexComponent::Float32, 2 }, offsetof(WorldVertex, LightUV) };
        if (!state->Hooks.HookFunction(black::DrawList::Draw, [this, device = session.Direct3D](auto& original, GPointer<black::DrawList> list)
        {
            const auto* display = black::Display::Get();
            const bool primary = display && list.Get() == &display->SceneLists.front();
            if (!primary && (!display || list.Get() != &display->Viewmodel))
            {
                original(list);
                return;
            }
            device->RecordFrame([&](auto& surface)
            {
                state->Render(surface, *display, primary);
            });
        }))
            Logger::Warn("graphics: scene lists unavailable");
        constexpr std::array Views = { graphics::World, graphics::Viewmodel };
        if (!composition.Attach(*this, 0, Views))
            Logger::Error("graphics: scene registration failed");
    }

    SceneRenderer::~SceneRenderer()
    {
        state->Composition.Detach(*this);
    }

    void SceneRenderer::Prepare(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        if (view.ID == graphics::World.Value)
        {
            data.PrepareWorld(owner);
            return;
        }
        if (view.ID != graphics::Viewmodel.Value || !data.Draw.Pipeline.VertexShader || !data.Draw.Pipeline.FragmentShader)
            return;
        std::size_t used = 0;
        for (const auto& entry : data.Entries)
        {
            if (!entry.Mesh || !entry.Transform || !entry.Material || entry.Material->Kind != 7)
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
            const PoseKey key = { material.Skeleton.GetAddress(), material.Remap.GetAddress(), material.InverseBind.GetAddress(), entry.Transform.GetAddress(), count };
            const auto active = std::span(data.Actors).first(used);
            if (const auto it = std::ranges::find(active, key, &Actor::Key); it != active.end())
            {
                data.Pending.push_back({ base, &mesh, it->Object });
                continue;
            }
            if (!Physical(key.Remap, count * sizeof(std::uint32_t)) || !Physical(key.Bind, count * sizeof(black::DrawTransform)))
                continue;
            const std::span remap(material.Remap.Get(), count);
            const auto bones = std::size_t(std::ranges::max(remap)) + 1;
            if (!Physical(key.Skeleton, bones * sizeof(black::DrawTransform)))
                continue;

            const auto palette = std::span(data.Matrices).first(count);
            if (!BuildSkinPalette({ material.Skeleton.Get(), bones }, remap, { material.InverseBind.Get(), count }, palette))
                continue;
            const graphics::Pose pose = { data.Local ? graphics::Affine{} : SceneTransform(*entry.Transform), palette };
            if (used == data.Actors.size())
                data.Actors.emplace_back();
            auto& actor = data.Actors[used];
            if (actor.Object.Generation && actor.Key != key)
            {
                static_cast<void>(owner.Destroy(actor.Object));
                actor = {};
            }
            if (!actor.Object.Generation)
            {
                const auto spawned = owner.Spawn(pose);
                if (!spawned)
                    continue;
                actor = { key, *spawned };
            }
            else if (!owner.Update(actor.Object, pose))
                continue;
            ++used;
            data.Pending.push_back({ base, &mesh, actor.Object });
        }
        while (data.Actors.size() > used)
        {
            static_cast<void>(owner.Destroy(data.Actors.back().Object));
            data.Actors.pop_back();
        }
    }

    void SceneRenderer::Record(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        const bool world = view.ID == graphics::World.Value;
        auto& draw = world ? data.World : data.Draw;
        draw.State.Viewport = draw.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        std::size_t submitted = 0;
        for (const auto& item : data.Pending)
        {
            draw.Textures[0] = item.Base;
            draw.Textures[1] = item.Light;
            const auto& mesh = *item.Mesh;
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
        }
        if (world)
        {
            if (submitted && !data.WorldReported)
            {
                Logger::Info("graphics: opaque world submitted {} strips ({} meshes, {} transforms)", submitted, data.Pending.size(), data.Transforms.size());
                data.WorldReported = true;
            }
            return;
        }
        if (submitted && !data.Reported)
        {
            Logger::Info("graphics: first-person scene submitted {} strips (distinct palettes = {})", submitted, data.Actors.size());
            data.Reported = true;
        }
    }
}
