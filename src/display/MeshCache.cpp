#include <foundry/display/MeshCache.hpp>

#include <foundry/black/DrawMesh.hpp>
#include <foundry/graphics/Mesh.hpp>
#include <foundry/host/support/ContentHash.hpp>

#include <algorithm>

namespace foundry::display
{
    namespace
    {
        using host::support::MemoryWatch;
        namespace render = host::render;

        /// @param address First title byte.
        /// @param bytes Length to consume.
        /// @return Whether the entire range is in physical memory.
        bool Physical(bjit::guest::Address address, std::size_t bytes)
        {
            return address >= MemoryWatch::PhysicalWindow && std::uint64_t(address) + bytes <= MemoryWatch::PhysicalWindow + MemoryWatch::PhysicalSize;
        }

        /// Content identity of a single independently mutable source range.
        struct Source
        {
            MemoryWatch::RangeState Range; ///< Observed physical pages.
            std::size_t Size = 0;          ///< Number of bytes compared.
            std::uint64_t Hash = 0;        ///< Fingerprint after a possible write.

            /// @param watch Physical write tracker.
            /// @param address Validated title address.
            /// @param bytes Nonempty source length.
            /// @return Whether a device update is needed even without page tracking.
            bool Changed(MemoryWatch& watch, bjit::guest::Address address, std::size_t bytes)
            {
                if (!watch.IsChanged(address, bytes, Range) && Size == bytes)
                    return false;
                const auto hash = host::support::HashContents(bjit::guest::ToPointer<const std::byte>(address), bytes);
                if (Size == bytes && Hash == hash)
                    return false;
                Size = bytes;
                Hash = hash;
                return true;
            }
        };

        /// One independently dirty slice of the mesh index buffer.
        struct Strip
        {
            Source Indices;           ///< Source elements in guest memory.
            std::uint16_t First = 0;  ///< Lowest vertex index.
            std::uint16_t Last = 0;   ///< Highest vertex index.
            std::uint32_t Offset = 0; ///< Packed start in elements.
            std::uint32_t Count = 0;  ///< Zero for rejected strips.
            bool Upload = false;      ///< New contents or changed packing.
        };

        /// One recording-order allocation.
        struct Buffer
        {
            render::BufferHandle Handle; ///< Owned geometry storage.
            std::size_t Size = 0;        ///< Byte capacity.

            /// @param recorder Device owning the buffer.
            /// @param bytes Required size.
            /// @return Whether the previous contents were discarded.
            bool Resize(render::Renderer& recorder, std::size_t bytes)
            {
                if (Handle && Size == bytes)
                    return false;
                recorder.DestroyBuffer(Handle);
                Handle = recorder.CreateBuffer(bytes);
                Size = bytes;
                return true;
            }
        };
    }

    /// Ordered strips sharing one vertex window and one packed index allocation.
    struct MeshCache::Entry
    {
        render::Renderer& Recorder;         ///< Owner of both allocations.
        std::uint64_t Frame = 0;            ///< Latest use in any view.
        Buffer Vertices;                    ///< Stream zero, without the unused prefix.
        Buffer Indices;                     ///< Independent 16-bit strips.
        Source Window;                      ///< Observed vertex bytes.
        std::vector<Strip> Strips;          ///< Persistent per-strip dirty state.
        std::int32_t Base = 0;              ///< Signed adjustment for the shared vertex window.
        std::unique_ptr<GroundCover> Cover; ///< Optional placement buffer.

        /// @param renderer Recorder outliving the entry.
        explicit Entry(render::Renderer& renderer) :
            Recorder(renderer)
        {
        }

        /// Retire both buffers after the last submitted batch.
        ~Entry()
        {
            Recorder.DestroyBuffer(Vertices.Handle);
            Recorder.DestroyBuffer(Indices.Handle);
        }

        /// @param tracker Physical write tracker.
        /// @param mesh Vertex origin and stride.
        /// @param strips Validated title records in submission order.
        /// @return Whether any valid geometry is resident.
        bool Prepare(MemoryWatch& tracker, const black::DrawMesh& mesh, std::span<const black::DrawStrip> strips)
        {
            Frame = Recorder.GetFrameIndex();
            Strips.resize(strips.size());
            std::uint32_t count = 0;
            std::uint16_t first = 0xFFFF;
            std::uint16_t last = 0;
            for (std::size_t i = 0; i < strips.size(); ++i)
            {
                const auto& strip = strips[i];
                auto& slot = Strips[i];
                const auto address = strip.Indices.GetAddress();
                const auto bytes = strip.Count * sizeof(std::uint16_t);
                if (strip.Primitive != 6 || strip.Count < 3 || address % 2 || !Physical(address, bytes))
                {
                    slot.Count = 0;
                    continue;
                }
                const bool changed = slot.Indices.Changed(tracker, address, bytes);
                if (changed)
                {
                    const auto bounds = std::ranges::minmax(std::span(strip.Indices.Get(), strip.Count));
                    slot.First = bounds.min;
                    slot.Last = bounds.max;
                }
                if (std::uint64_t(mesh.VertexOffset) + (slot.Last + 1ull) * mesh.Stride > MemoryWatch::PhysicalSize)
                {
                    slot.Count = 0;
                    continue;
                }
                if (count + strip.Count > MemoryWatch::PhysicalSize / sizeof(std::uint16_t))
                    return false;
                slot.Upload |= changed || slot.Offset != count || !slot.Count;
                slot.Count = strip.Count;
                slot.Offset = count;
                count += strip.Count;
                first = std::min(first, slot.First);
                last = std::max(last, slot.Last);
            }
            if (!count)
                return false;
            Base = -static_cast<std::int32_t>(first);
            const auto address = MemoryWatch::PhysicalWindow + mesh.VertexOffset + first * mesh.Stride;
            const auto bytes = (last - first + 1u) * mesh.Stride;
            const bool resize = Indices.Resize(Recorder, count * sizeof(std::uint16_t));
            const bool moved = Vertices.Resize(Recorder, bytes);
            if (!Indices.Handle || !Vertices.Handle)
                return false;
            if (Window.Changed(tracker, address, bytes) || moved)
                Recorder.UpdateBuffer(Vertices.Handle, 0, { bjit::guest::ToPointer<const std::byte>(address), bytes });
            for (std::size_t i = 0; i < strips.size(); ++i)
            {
                auto& slot = Strips[i];
                if (slot.Count && (resize || slot.Upload))
                    Recorder.UpdateBuffer(Indices.Handle, slot.Offset * sizeof(std::uint16_t), std::as_bytes(std::span(strips[i].Indices.Get(), slot.Count)));
                slot.Upload = false;
            }
            return true;
        }
    };

    MeshCache::MeshCache(host::render::Renderer& renderer, host::support::MemoryWatch& tracker) noexcept :
        recorder(renderer),
        watch(tracker)
    {
    }

    MeshCache::~MeshCache() = default;

    MeshCache::Entry* MeshCache::Bind(const black::DrawMesh& mesh, std::int32_t count, host::render::VertexBufferRange& vertices)
    {
        const auto address = mesh.Strips.GetAddress();
        if (count <= 0 || !mesh.Stride || !Physical(address, count * sizeof(black::DrawStrip)))
            return nullptr;
        auto& entry = entries[address];
        if (!entry)
            entry = std::make_unique<Entry>(recorder);
        if (!entry->Prepare(watch, mesh, { mesh.Strips.Get(), static_cast<std::size_t>(count) }))
            return nullptr;
        vertices = { entry->Vertices.Handle };
        return entry.get();
    }

    const MeshCache::Entry* MeshCache::Prepare(graphics::Instance object, const black::DrawMesh& mesh, host::render::VertexBufferRange& vertices)
    {
        const auto* entry = Bind(mesh, mesh.Count, vertices);
        if (!entry)
            return nullptr;
        sections.clear();
        for (const auto& strip : entry->Strips)
            if (strip.Count)
                sections.push_back({ object, strip.Count, strip.Offset, entry->Base });
        return entry;
    }

    std::size_t MeshCache::Record(graphics::Provider& owner, graphics::Instance object, const black::DrawMesh& mesh, const graphics::MeshMaterial& material)
    {
        graphics::MeshBuffers buffers;
        const auto* entry = Prepare(object, mesh, buffers.Vertices);
        if (!entry)
            return 0;
        buffers.Indices = entry->Indices.Handle;
        buffers.Topology = render::Topology::TriangleStrip;
        return owner.DrawMesh(0, buffers, material, sections) ? sections.size() : 0;
    }

    std::size_t MeshCache::Record(graphics::Provider& owner, graphics::Instance object, const black::DrawMesh& mesh, host::render::DrawCall& draw)
    {
        const auto* entry = Prepare(object, mesh, draw.VertexBuffers[0]);
        if (!entry)
            return 0;
        return owner.Draw(0, draw, entry->Indices.Handle, sections) ? sections.size() : 0;
    }

    std::size_t MeshCache::Record(const black::DrawMesh& mesh, host::render::DrawCall& draw)
    {
        const auto* entry = Bind(mesh, mesh.Count, draw.VertexBuffers[0]);
        if (!entry)
            return 0;
        ranges.clear();
        for (const auto& strip : entry->Strips)
            if (strip.Count)
                ranges.push_back({ strip.Count, 1, strip.Offset, entry->Base });
        recorder.Draw(draw, { entry->Indices.Handle, ranges });
        return ranges.size();
    }

    std::size_t MeshCache::RecordGround(const black::GrassField& field, const graphics::View& view, const std::array<float, 2>& light, host::render::DrawCall& draw)
    {
        if (!field.Definition || field.Definition->Count < 1 || field.Definition->Stride != sizeof(black::GrassVertex))
            return 0;
        auto* entry = Bind(*field.Definition, 1, draw.VertexBuffers[0]);
        if (!entry)
            return 0;
        if (!entry->Cover)
            entry->Cover = std::make_unique<GroundCover>(recorder);
        return entry->Cover->Record(watch, view, field, light, draw, entry->Indices.Handle, entry->Strips.front().Count, entry->Base);
    }

    void MeshCache::EndFrame()
    {
        const auto frame = recorder.GetFrameIndex();
        std::erase_if(entries, [frame](const auto& item)
        {
            return frame - item.second->Frame > 1;
        });
    }
}
