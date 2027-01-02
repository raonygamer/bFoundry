#include <foundry/graphics/Mesh.hpp>
#include <foundry/graphics/Scene.hpp>

#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/support/ContentHash.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstring>
#include <vector>

namespace foundry::graphics
{
    namespace
    {
        /// Allocation identities stay distinct even across simultaneous scenes and provider reloads.
        std::atomic_uint64_t NextInstance = 1;

        /// Matrix interval used for both free space and consecutive uploads.
        struct Range
        {
            std::uint32_t First = 0; ///< First matrix in the CPU arena.
            std::uint32_t Count = 0; ///< Length in matrices.
        };

        /// Live only at the first matrix of an allocation.
        struct Record
        {
            const Provider* Owner = nullptr; ///< Checked before any mutation or submission.
            std::uint64_t Generation = 0;    ///< Identity assigned when reserving the range.
            std::uint32_t Count = 0;         ///< World and joint matrix count.
            std::uint64_t Changed = 0;       ///< Frame in which the selected bank was last written.
            std::uint64_t Seen = 0;          ///< Frame of the last submitted section.
            std::uint32_t Views = 0;         ///< View bits at Seen.
            std::uint32_t PriorViews = 0;    ///< View bits immediately before Seen.
            bool Upper = false;              ///< Current transform resides in the second bank.
            bool Reset = true;               ///< A discontinuity is pending for the next upload.
            bool Continuous = false;         ///< The last bank switch retained a valid previous transform.
        };
    }

    static_assert(std::tuple_size_v<decltype(SceneUniforms::Instances)> == host::render::InstanceBatch::Capacity);
    static_assert(sizeof(Affine) == 48 && sizeof(InstanceData) == 16);
    static_assert(offsetof(SceneUniforms, Instances) == 128 && sizeof(SceneUniforms) <= 16384);

    /// CPU pose arena and the table banks referenced by the current frame.
    struct Scene::Storage
    {
        MeshPrograms* Programs = nullptr;                                                           ///< Borrowed from the owning composition.
        std::array<std::uint64_t, MaxViews> LightVersions = {};                                     ///< Stationary lightmap constants per camera.
        host::render::Renderer& Recorder;                                                           ///< Receives work in title thread order.
        host::render::BufferHandle Table;                                                           ///< One bank for current poses, two when retaining history.
        std::array<host::render::IndexedInstance, host::render::InstanceBatch::Capacity> Instances; ///< Scratch reused after snapshotting each batch.
        std::vector<Affine> Matrices;                                                               ///< Latest poses, packed in contiguous world and skin ranges.
        std::vector<Record> Records;                                                                ///< Allocation metadata addressed by instance slot.
        std::vector<std::uint64_t> Dirty;                                                           ///< One bit per changed starting slot.
        std::vector<Range> Free;                                                                    ///< Disjoint free intervals in increasing order.
        std::array<View, MaxViews> Cameras;                                                         ///< Last sealed projection and extent per view.
        std::array<std::array<Projection, 2>, MaxViews> Headers;                                    ///< Current and prior projection per view.
        std::array<std::uint64_t, MaxViews> Versions = {};                                          ///< Cached vertex header hashes, invalidated at seal.
        std::uint32_t Valid = 0;                                                                    ///< Cameras retaining history in this frame.
        std::uint32_t Views = 0;                                                                    ///< Number of active view slots.
        std::uint64_t Frame = 0;                                                                    ///< Incremented once for each successful seal.
        bool History = false;                                                                       ///< Whether the table holds both current and prior poses.
        bool Sealed = false;                                                                        ///< Draws allowed and editing closed.

        /// @param recorder Destination for the scene's commands.
        /// @param count Bounded capacity in affine matrices.
        Storage(host::render::Renderer& recorder, std::uint32_t count) :
            Recorder(recorder),
            Matrices(count),
            Records(count),
            Dirty((std::size_t(count) + 63) / 64)
        {
            // Alternating occupied and free rows produce the most fragments. Leave room for one insertion before merging.
            Free.reserve(count / 2 + 2);
            Free.push_back({ 0, count });
        }

        /// @param owner Provider attempting access.
        /// @param object Untrusted instance reference.
        /// @return True only for a current allocation made by this provider.
        bool Owns(const Provider& owner, Instance object) const noexcept
        {
            return object.Slot < Records.size() && Records[object.Slot].Owner == &owner && Records[object.Slot].Generation == object.Generation;
        }

        /// @param first First matrix of a validated allocation.
        /// @param pose New transform and joint palette.
        void Set(std::uint32_t first, const Pose& pose)
        {
            Matrices[first] = pose.World;
            std::ranges::copy(pose.Skin, Matrices.begin() + first + 1);
            Records[first].Reset |= pose.Teleport;
            Dirty[first / 64] |= std::uint64_t{ 1 } << (first % 64);
        }

        /// Return an interval to its neighbours without allocating during teardown.
        /// @param first First matrix of the live allocation.
        void Release(std::uint32_t first) noexcept
        {
            const auto count = Records[first].Count;
            Records[first] = {};
            Dirty[first / 64] &= ~(std::uint64_t{ 1 } << (first % 64));
            auto it = std::ranges::lower_bound(Free, first, {}, &Range::First);
            if (it != Free.begin() && (it - 1)->First + (it - 1)->Count == first)
            {
                --it;
                it->Count += count;
            }
            else
                it = Free.insert(it, { first, count });
            if (it + 1 != Free.end() && it->First + it->Count == (it + 1)->First)
            {
                it->Count += (it + 1)->Count;
                Free.erase(it + 1);
            }
        }

        /// Upload each changed allocation once, combining adjacent changes to the same bank.
        /// @param rebuild A change of history demand requires a fresh table.
        void Upload(bool rebuild)
        {
            Range pending;
            bool upper = false;
            const auto flush = [&]
            {
                if (pending.Count && Table)
                {
                    const auto start = pending.First + (upper ? Matrices.size() : 0);
                    Recorder.UpdateBuffer(Table, start * sizeof(Affine), std::as_bytes(std::span(Matrices).subspan(pending.First, pending.Count)));
                }
            };
            for (std::size_t word = 0; word < Dirty.size(); ++word)
            {
                auto bits = rebuild ? ~std::uint64_t{ 0 } : Dirty[word];
                Dirty[word] = 0;
                while (bits)
                {
                    const auto first = static_cast<std::uint32_t>(word * 64 + std::countr_zero(bits));
                    bits &= bits - 1;
                    if (first >= Records.size() || !Records[first].Owner)
                        continue;
                    auto& record = Records[first];
                    record.Continuous = History && !rebuild && !record.Reset;
                    record.Upper = record.Continuous && !record.Upper;
                    record.Reset = false;
                    record.Changed = Frame;
                    if (upper != record.Upper || pending.First + pending.Count != first)
                    {
                        flush();
                        pending = { first, 0 };
                        upper = record.Upper;
                    }
                    pending.Count += record.Count;
                }
            }
            flush();
        }

        /// Resolve the prior bank only for consecutive visibility in this camera.
        /// @param first First row of an owned allocation.
        /// @param mask Bit for the current view.
        /// @return Compact shader reference for this section.
        InstanceData Reference(std::uint32_t first, std::uint32_t mask) noexcept
        {
            auto& record = Records[first];
            if (record.Seen != Frame)
            {
                record.PriorViews = record.Seen + 1 == Frame ? record.Views : 0;
                record.Seen = Frame;
                record.Views = 0;
            }
            record.Views |= mask;
            const auto capacity = static_cast<std::uint32_t>(Matrices.size());
            const auto current = first + (record.Upper ? capacity : 0);
            const bool changed = record.Changed == Frame;
            const bool valid = (mask & Valid & record.PriorViews) && (!changed || record.Continuous);
            const auto previous = valid && changed ? first + (record.Upper ? 0 : capacity) : current;
            return { current, previous, record.Count - 1, valid ? 1u : 0u };
        }
    };

    View View::RelativeTo(const Affine& localToWorld) const noexcept
    {
        // Compose once so nearby geometry need not round-trip through large world coordinates per vertex.
        View result = *this;
        const auto& rows = localToWorld.Rows;
        for (std::size_t column = 0; column < 4; ++column)
        {
            for (std::size_t row = 0; row < 4; ++row)
            {
                result.Clip[4 * column + row] = Clip[row] * rows[column] + Clip[4 + row] * rows[4 + column] + Clip[8 + row] * rows[8 + column];
                if (column == 3)
                    result.Clip[4 * column + row] += Clip[12 + row];
            }
        }
        return result;
    }

    Scene::Scene(host::render::Renderer& recorder, std::uint32_t matrices) :
        storage(std::make_unique<Storage>(recorder, matrices))
    {
    }

    Scene::Scene(host::render::Renderer& recorder, std::uint32_t matrices, MeshPrograms& programs) :
        Scene(recorder, matrices)
    {
        storage->Programs = &programs;
    }

    Scene::~Scene()
    {
        storage->Recorder.DestroyBuffer(storage->Table);
    }

    Result<void> Scene::Seal(std::span<const View> cameras, bool history)
    {
        auto& data = *storage;
        if (data.Sealed)
            return std::unexpected(Error::WrongPhase);
        if (cameras.empty() || cameras.size() > MaxViews)
            return std::unexpected(Error::InvalidView);
        for (std::size_t i = 0; i < cameras.size(); ++i)
        {
            const auto& camera = cameras[i];
            const auto prior = cameras.first(i);
            if (!camera.ID || !camera.Size.Width || !camera.Size.Height || std::ranges::find(prior, camera.ID, &View::ID) != prior.end())
                return std::unexpected(Error::InvalidView);
        }
        // Procedural views can have no matrix users. Defer storage until a provider spawns an instance.
        const bool populated = data.Free.size() != 1 || data.Free.front().Count != data.Matrices.size();
        const auto& features = data.Recorder.GetCapabilities();
        const bool deviceStorage = features.MaxVertexStorageBytes || features.Backend != host::render::BackendKind::Null;
        const bool rebuild = !data.Frame || data.History != history || (deviceStorage && populated && !data.Table);
        if (rebuild && !populated)
        {
            data.Recorder.DestroyBuffer(data.Table);
            data.Table = {};
        }
        else if (rebuild && deviceStorage)
        {
            const auto size = data.Matrices.size() * sizeof(Affine) * (history ? 2 : 1);
            const auto table = data.Recorder.CreateBuffer(size, host::render::BufferUsage::VertexStorage);
            if (!table)
                return std::unexpected(Error::Unsupported);
            data.Recorder.DestroyBuffer(data.Table);
            data.Table = table;
        }
        data.Valid = 0;
        for (std::size_t i = 0; i < cameras.size(); ++i)
        {
            const auto& camera = cameras[i];
            auto& old = data.Cameras[i];
            const bool continuous = history && !rebuild && i < data.Views && camera.ID == old.ID && camera.Size == old.Size && !camera.Cut;
            if (continuous)
                data.Valid |= 1u << i;
            data.Headers[i] = { camera.Clip, continuous ? old.Clip : camera.Clip };
            data.Versions[i] = 0;
            data.LightVersions[i] = 0;
            old = camera;
        }
        data.Views = static_cast<std::uint32_t>(cameras.size());
        data.History = history;
        ++data.Frame;
        data.Upload(rebuild);
        data.Sealed = true;
        return {};
    }

    void Scene::EndFrame() noexcept
    {
        storage->Sealed = false;
    }

    Provider::Provider(Scene& owner) :
        scene(owner)
    {
    }

    Provider::~Provider()
    {
        auto& data = *scene.storage;
        for (std::uint32_t i = 0; i < data.Records.size(); ++i)
        {
            if (data.Records[i].Owner == this)
                data.Release(i);
        }
    }

    Result<Instance> Provider::Spawn(const Pose& pose)
    {
        auto& data = *scene.storage;
        if (data.Sealed)
            return std::unexpected(Error::WrongPhase);
        const auto it = std::ranges::find_if(data.Free, [&](Range range)
        {
            return range.Count > pose.Skin.size();
        });
        if (it == data.Free.end())
            return std::unexpected(Error::Capacity);
        const auto count = static_cast<std::uint32_t>(pose.Skin.size() + 1);
        const auto first = it->First;
        it->First += count;
        it->Count -= count;
        if (!it->Count)
            data.Free.erase(it);
        const auto generation = NextInstance.fetch_add(1, std::memory_order_relaxed);
        data.Records[first] = { this, generation, count };
        data.Set(first, pose);
        return Instance{ first, generation };
    }

    Result<void> Provider::Update(Instance object, const Pose& pose)
    {
        auto& data = *scene.storage;
        if (data.Sealed)
            return std::unexpected(Error::WrongPhase);
        if (!data.Owns(*this, object))
            return std::unexpected(Error::InvalidInstance);
        if (pose.Skin.size() != data.Records[object.Slot].Count - 1)
            return std::unexpected(Error::InvalidPose);
        // Submitting a static object again should neither switch its bank nor upload its palette.
        const auto* current = data.Matrices.data() + object.Slot;
        if (!pose.Teleport && std::memcmp(current, &pose.World, sizeof(Affine)) == 0 &&
            (pose.Skin.empty() || std::memcmp(current + 1, pose.Skin.data(), pose.Skin.size_bytes()) == 0))
            return {};
        data.Set(object.Slot, pose);
        return {};
    }

    Result<void> Provider::Destroy(Instance object)
    {
        auto& data = *scene.storage;
        if (data.Sealed)
            return std::unexpected(Error::WrongPhase);
        if (!data.Owns(*this, object))
            return std::unexpected(Error::InvalidInstance);
        data.Release(object.Slot);
        return {};
    }

    void MeshState::Apply(host::render::DrawCall& draw) const noexcept
    {
        using namespace host::render;
        draw.State.DepthWrite = DepthWrite;
        draw.State.Cull = TwoSided ? CullMode::None : CullMode::Back;
        auto& blend = draw.Pipeline.Blend;
        blend = {};
        if (Blend == MeshBlend::Opaque)
            return;
        blend.Enable = true;
        blend.SourceColor = blend.SourceAlpha = BlendFactor::SourceAlpha;
        blend.DestinationColor = blend.DestinationAlpha = Blend == MeshBlend::Alpha ? BlendFactor::InverseSourceAlpha : BlendFactor::One;
        if (Blend == MeshBlend::Subtract)
            blend.ColorOperation = blend.AlphaOperation = BlendOperation::ReverseSubtract;
    }

    Result<void> Provider::DrawMesh(std::uint32_t view, const MeshBuffers& mesh, const MeshMaterial& material, std::span<const Section> sections, std::span<const host::render::DrawBounds> bounds)
    {
        auto& data = *scene.storage;
        if (!data.Sealed || !data.Recorder.IsInPass())
            return std::unexpected(Error::WrongPhase);
        if (view >= data.Views)
            return std::unexpected(Error::InvalidView);
        if (!data.Programs)
            return std::unexpected(Error::Unsupported);
        if (!mesh.Vertices.Buffer || !mesh.Indices || sections.empty() || (!material.Base.Texture && !material.Base.Target))
            return std::unexpected(Error::InvalidBatch);

        const auto& camera = data.Cameras[view];
        const auto submit = [&](host::render::DrawCall& call, const auto& parameters, std::uint64_t* version = nullptr) -> Result<void>
        {
            if (!call.Pipeline.VertexShader || !call.Pipeline.FragmentShader)
                return std::unexpected(Error::Unsupported);
            call.State.Viewport = call.State.Scissor = { 0, 0, camera.Size.Width, camera.Size.Height };
            call.Pipeline.PrimitiveTopology = mesh.Topology;
            call.VertexBuffers[0] = mesh.Vertices;
            call.WideIndices = mesh.WideIndices;
            material.State.Apply(call);
            call.Textures[0] = material.Base;
            const auto bytes = std::as_bytes(std::span(&parameters, 1));
            if (version && !*version)
                *version = host::support::HashContents(bytes.data(), bytes.size());
            call.FragmentUniforms = { bytes, version ? *version : 0 };
            const auto result = Draw(view, call, mesh.Indices, sections, bounds);
            call.FragmentUniforms = {};
            return result;
        };

        struct Mapped
        {
            LinearFog Fog;
            float Value;
        };

        struct Diffuse
        {
            LinearFog Fog;
            Irradiance Lighting;
        };

        struct Skin
        {
            LinearFog Fog;
            std::array<float, 4> Cutoff;
            Irradiance Lighting;
        };

        static_assert(offsetof(Mapped, Value) == 32 && sizeof(Mapped) == 36);
        static_assert(offsetof(Diffuse, Lighting) == 32 && offsetof(Skin, Lighting) == 48);
        auto& programs = *data.Programs;
        switch (material.Mode)
        {
        case Shading::VertexColor:
            return submit(programs.Color, Mapped{ camera.Fog, material.Lighting.Tint[3] });
        case Shading::Lightmap:
            if (!material.Light.Texture && !material.Light.Target)
                return std::unexpected(Error::InvalidBatch);
            programs.World.Textures[1] = material.Light;
            return submit(programs.World, Mapped{ camera.Fog, material.Scroll }, material.Scroll == 0.f ? &data.LightVersions[view] : nullptr);
        case Shading::Diffuse:
            return submit(programs.Surface, Diffuse{ camera.Fog, material.Lighting });
        case Shading::Skinned:
            return submit(programs.Character, Skin{ camera.Fog, { material.Lighting.Tint[3] }, material.Lighting });
        }
        return std::unexpected(Error::InvalidBatch);
    }

    Result<void> Provider::Draw(std::uint32_t view, const host::render::DrawCall& state, host::render::BufferHandle indices, std::span<const Section> sections, std::span<const host::render::DrawBounds> bounds)
    {
        auto& data = *scene.storage;
        if (!data.Sealed || !data.Recorder.IsInPass())
            return std::unexpected(Error::WrongPhase);
        if (view >= data.Views)
            return std::unexpected(Error::InvalidView);
        if (!bounds.empty() && bounds.size() != sections.size())
            return std::unexpected(Error::InvalidBatch);
        if (!indices || !state.Indices.empty() || !state.VertexUniforms.Bytes.empty() || state.VertexStorage || state.Fallback.VertexShader)
            return std::unexpected(Error::InvalidBatch);
        for (const auto& section : sections)
        {
            if (!section.Count)
                return std::unexpected(Error::InvalidBatch);
            if (!data.Owns(*this, section.Object))
                return std::unexpected(Error::InvalidInstance);
        }

        const auto header = std::as_bytes(std::span(data.Headers[view]));
        auto& version = data.Versions[view];
        if (!version)
            version = host::support::HashContents(header.data(), header.size());
        host::render::Frustum camera;
        if (!bounds.empty())
            camera = host::render::Frustum::FromClip(data.Cameras[view].Clip);
        while (!sections.empty())
        {
            const auto count = std::min(sections.size(), data.Instances.size());
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto& part = sections[i];
                const auto instance = data.Reference(part.Object.Slot, 1u << view);
                data.Instances[i] = { part.Count, part.FirstIndex, part.VertexOffset, std::bit_cast<std::array<std::uint32_t, 4>>(instance) };
            }
            if (data.Table)
            {
                host::render::InstanceBatch batch = { indices, data.Table, { header, version }, std::span(data.Instances).first(count) };
                if (!bounds.empty())
                {
                    batch.Camera = &camera;
                    batch.Bounds = bounds.first(count);
                    bounds = bounds.subspan(count);
                }
                data.Recorder.DrawInstances(state, batch);
            }
            sections = sections.subspan(count);
        }
        return {};
    }
}
