#include <foundry/graphics/Scene.hpp>

#include <foundry/host/render/Renderer.hpp>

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

    static_assert(sizeof(Affine) == 48 && sizeof(InstanceData) == 16);
    static_assert(offsetof(SceneUniforms, Instances) == 128 && sizeof(SceneUniforms) <= 16384);

    /// CPU pose arena and the table banks referenced by the current frame.
    struct Scene::Storage
    {
        host::render::Renderer& Recorder;                                                             ///< Receives work in title thread order.
        host::render::BufferHandle Table;                                                             ///< One bank for current poses, two when retaining history.
        SceneUniforms Uniforms;                                                                       ///< Reused until each batch has been copied into the recorder.
        std::array<host::render::IndexedDraw, std::tuple_size_v<decltype(Uniforms.Instances)>> Draws; ///< Scratch for ordered runs.
        std::vector<Affine> Matrices;                                                                 ///< Latest poses, packed in contiguous world and skin ranges.
        std::vector<Record> Records;                                                                  ///< Allocation metadata addressed by instance slot.
        std::vector<std::uint64_t> Dirty;                                                             ///< One bit per changed starting slot.
        std::vector<Range> Free;                                                                      ///< Disjoint free intervals in increasing order.
        std::array<View, MaxViews> Cameras;                                                           ///< Last sealed projection and extent per view.
        std::array<Projection, MaxViews> Previous;                                                    ///< Previous valid projection or the current one on reset.
        std::uint32_t Valid = 0;                                                                      ///< Cameras retaining history in this frame.
        std::uint32_t Views = 0;                                                                      ///< Number of active view slots.
        std::uint64_t Frame = 0;                                                                      ///< Incremented once for each successful seal.
        bool History = false;                                                                         ///< Whether the table holds both current and prior poses.
        bool Sealed = false;                                                                          ///< Draws allowed and editing closed.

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
            data.Previous[i] = continuous ? old.Clip : camera.Clip;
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

        auto& uniforms = data.Uniforms;
        uniforms.Clip = data.Cameras[view].Clip;
        uniforms.PreviousClip = data.Previous[view];
        auto& draws = data.Draws;
        auto call = state;
        call.Pipeline.ColorFormat = data.Recorder.GetCurrentPass()->ColorFormat;
        call.VertexStorage = data.Table;
        host::render::Frustum camera;
        if (!bounds.empty())
            camera = host::render::Frustum::FromClip(uniforms.Clip);
        while (!sections.empty())
        {
            const auto count = std::min(sections.size(), uniforms.Instances.size());
            std::size_t used = 0;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto& part = sections[i];
                uniforms.Instances[i] = data.Reference(part.Object.Slot, 1u << view);
                if (used && bounds.empty())
                {
                    auto& last = draws[used - 1];
                    if (last.FirstIndex == part.FirstIndex && last.Count == part.Count && last.VertexOffset == part.VertexOffset)
                    {
                        ++last.InstanceCount;
                        continue;
                    }
                }
                draws[used++] = { part.Count, 1, part.FirstIndex, part.VertexOffset, i };
            }
            const auto bytes = offsetof(SceneUniforms, Instances) + count * sizeof(InstanceData);
            call.VertexUniforms = { std::as_bytes(std::span(&uniforms, 1)).first(bytes) };
            if (data.Table)
            {
                const auto ranges = std::span(draws).first(used);
                if (bounds.empty())
                    data.Recorder.Draw(call, { indices, ranges });
                else
                {
                    data.Recorder.Draw(call, { indices, ranges, &camera, bounds.first(count) });
                    bounds = bounds.subspan(count);
                }
            }
            sections = sections.subspan(count);
        }
        return {};
    }
}
