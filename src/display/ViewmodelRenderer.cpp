#include <foundry/display/ViewmodelRenderer.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/support/ContentHash.hpp>
#include <foundry/host/support/MemoryWatch.hpp>

#include <runner/package/Input.hpp>

#include <algorithm>
#include <limits>

namespace foundry::display
{
    /// Title resources borrowed synchronously while drawing the equipped item.
    namespace
    {
        using host::support::MemoryWatch;
        namespace render = host::render;

        /// @param recorder Shader owner.
        /// @param stage Stage of the packaged program.
        /// @param file SPIR-V module in the runtime package.
        /// @return Empty handle for missing, malformed or oversized modules.
        render::ShaderHandle LoadShader(render::Renderer& recorder, render::ShaderStage stage, const runner::package::Path& file)
        {
            if (!file.IsFile())
                return {};
            const auto size = file.GetSize();
            if (size < 20 || size > 1024 * 1024 || size % 4 != 0)
                return {};
            std::vector<std::uint32_t> module(size / 4);
            runner::package::Input stream(file);
            if (!stream.read(reinterpret_cast<char*>(module.data()), static_cast<std::streamsize>(size)) || module.front() != 0x07230203)
                return {};
            return recorder.CreateShader(stage, module);
        }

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

        /// A prepared draw with no borrowed references to the scene provider.
        struct Submission
        {
            const black::DrawMesh* Mesh; ///< Borrowed until the end of the list hook.
            graphics::Instance Object;   ///< Animated object to draw.
        };
    }

    /// State owned by the title producer. Its lifetime is bounded by the renderer and guest machine.
    struct ViewmodelRenderer::State
    {
        render::Renderer& Recorder;                                                     ///< Device resource owner.
        graphics::Composition& Composition;                                             ///< Shared producer registrations.
        MemoryWatch Watch;                                                              ///< Guest write generations shared across strips.
        render::DrawCall Draw;                                                          ///< Pipeline and bindings reused for each strip.
        std::array<graphics::Affine, std::numeric_limits<std::int8_t>::max()> Matrices; ///< Reused scratch space for one signed-byte joint count.
        std::vector<Geometry> Strips;                                                   ///< Geometry in list order.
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
            Hooks(*session.Runner.Machine)
        {
            if (session.Options.WriteTracking)
                Watch.Attach(*session.Runner.Machine);
        }

        /// Retire the remaining resident buffers and programs in command order.
        ~State()
        {
            Trim(0);
            Recorder.DestroyShader(Draw.Pipeline.VertexShader);
            Recorder.DestroyShader(Draw.Pipeline.FragmentShader);
        }

        /// @param used Number of geometry slots still referenced by this list.
        void Trim(std::size_t used)
        {
            while (Strips.size() > used)
            {
                Recorder.DestroyBuffer(Strips.back().Indices.Buffer);
                Recorder.DestroyBuffer(Strips.back().Vertices.Buffer);
                Strips.pop_back();
            }
        }

        /// @param surface Current frame.
        /// @param display Active camera and first-person list.
        void Render(render::FrameSurface& surface, const black::Display& display)
        {
            const auto frame = Recorder.GetFrameIndex();
            if (frame == LastFrame)
                return;
            const auto& list = display.Viewmodel;
            auto view = SceneView(display, graphics::Viewmodel.Value, surface.Begin(), frame != LastFrame + 1);
            LastFrame = frame;
            if (list.Entries && list.Count <= list.Capacity && !list.Order)
                Entries = { list.Entries.Get(), list.Count };
            Local = !Entries.empty() && Entries.front().Transform && std::ranges::all_of(Entries, [&](const auto& entry)
            {
                return entry.Transform.GetAddress() == Entries.front().Transform.GetAddress();
            });
            if (Local)
                view = view.RelativeTo(SceneTransform(*Entries.front().Transform));
            const auto result = Composition.Render(view, false);
            Entries = {};
            Pending.clear();
            if (!result && !Failed)
            {
                Logger::Warn("graphics: first-person scene unavailable ({})", static_cast<unsigned>(result.error()));
                Failed = true;
            }
        }
    };

    ViewmodelRenderer::ViewmodelRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders) :
        state(std::make_unique<State>(session, composition))
    {
        auto& draw = state->Draw;
        auto& pipeline = draw.Pipeline;
        SetSkinLayout(pipeline);
        pipeline.VertexShader = LoadShader(state->Recorder, render::ShaderStage::Vertex, shaders / "Skin.vert.spv");
        pipeline.FragmentShader = LoadShader(state->Recorder, render::ShaderStage::Fragment, shaders / "Skin.frag.spv");
        if (!pipeline.VertexShader || !pipeline.FragmentShader)
            Logger::Warn("graphics: missing first-person shaders");
        pipeline.ColorFormat = render::Format::BGRA8;
        pipeline.DepthFormat = render::Format::Depth24Stencil8;
        pipeline.PrimitiveTopology = render::Topology::TriangleStrip;
        draw.State.DepthTest = true;
        draw.State.DepthWrite = true;
        if (!state->Hooks.HookFunction(black::DrawList::Draw, [this, device = session.Direct3D](auto& original, GPointer<black::DrawList> list)
        {
            const auto* display = black::Display::Get();
            if (!display || list.Get() != &display->Viewmodel)
            {
                original(list);
                return;
            }
            device->RecordFrame([&](auto& surface)
            {
                state->Render(surface, *display);
            });
        }))
            Logger::Warn("graphics: first-person list unavailable");
        composition.Attach(*this);
    }

    ViewmodelRenderer::~ViewmodelRenderer()
    {
        state->Composition.Detach(*this);
    }

    void ViewmodelRenderer::Prepare(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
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
            const auto count = static_cast<std::size_t>(material.Joints);
            const PoseKey key = { material.Skeleton.GetAddress(), material.Remap.GetAddress(), material.InverseBind.GetAddress(), entry.Transform.GetAddress(), count };
            const auto active = std::span(data.Actors).first(used);
            if (const auto it = std::ranges::find(active, key, &Actor::Key); it != active.end())
            {
                data.Pending.push_back({ &mesh, it->Object });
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
            data.Pending.push_back({ &mesh, actor.Object });
        }
        while (data.Actors.size() > used)
        {
            static_cast<void>(owner.Destroy(data.Actors.back().Object));
            data.Actors.pop_back();
        }
    }

    void ViewmodelRenderer::Record(graphics::Provider& owner, const graphics::View& view)
    {
        auto& data = *state;
        if (view.ID != graphics::Viewmodel.Value)
            return;
        auto& draw = data.Draw;
        draw.State.Viewport = draw.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        std::size_t used = 0;
        std::size_t submitted = 0;
        for (const auto& item : data.Pending)
        {
            const auto& mesh = *item.Mesh;
            for (const auto& strip : std::span(mesh.Strips.Get(), static_cast<std::size_t>(mesh.Count)))
            {
                if (used == data.Strips.size())
                    data.Strips.emplace_back();
                auto& geometry = data.Strips[used++];
                if (!geometry.Bind(data.Recorder, data.Watch, mesh, strip))
                    continue;
                draw.VertexBuffers[0].Buffer = geometry.Vertices.Buffer;
                const graphics::Section section = { item.Object, strip.Count, 0, -static_cast<std::int32_t>(geometry.First) };
                if (owner.Draw(0, draw, geometry.Indices.Buffer, std::span(&section, 1)))
                    ++submitted;
            }
        }
        data.Trim(used);
        if (submitted && !data.Reported)
        {
            Logger::Info("graphics: first-person scene submitted {} strips (distinct palettes = {})", submitted, data.Actors.size());
            data.Reported = true;
        }
    }
}
