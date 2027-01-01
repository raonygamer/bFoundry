#include <foundry/display/GroundCover.hpp>

#include <foundry/host/support/ContentHash.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    namespace
    {
        /// One instance in GroundCover.vert. The placement data remains in the storage buffer.
        struct Patch
        {
            std::array<float, 4> Origin; ///< World centre and patch radius.
            float Coverage;              ///< Fractional placement count.
            float FadeScale;             ///< Inverse width of the fade interval.
            std::uint32_t First;         ///< First placement in the storage buffer.
            std::uint32_t Count;         ///< Upper bound for the vertex selector.
        };

        /// Shared header followed by a variable number of sorted instances.
        struct Field
        {
            graphics::Projection Clip;     ///< World to clip.
            std::array<float, 4> Bend;     ///< Mesh displacement.
            std::array<float, 4> Wind;     ///< Horizontal wind direction.
            std::array<float, 4> Lighting; ///< Ambient offset and scale.
            std::array<Patch, 64> Patches; ///< Visible instances.
        };

        static_assert(sizeof(Patch) == 32 && offsetof(Field, Patches) == 112);
    }

    GroundCover::GroundCover(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    GroundCover::~GroundCover()
    {
        recorder.DestroyBuffer(placements);
    }

    void GroundCover::SetLayout(host::render::PipelineDescription& pipeline) noexcept
    {
        using black::GrassVertex;
        using host::render::VertexComponent;
        pipeline.BindingCount = 1;
        pipeline.Bindings = { { { sizeof(GrassVertex) } } };
        pipeline.AttributeCount = 4;
        pipeline.Attributes = { { { 0, 0, { VertexComponent::Float32, 3 }, offsetof(GrassVertex, Position) },
                                  { 1, 0, { VertexComponent::UInt32, 1 }, offsetof(GrassVertex, Placement) },
                                  { 2, 0, { VertexComponent::UNorm8BGRA, 4 }, offsetof(GrassVertex, Color) },
                                  { 3, 0, { VertexComponent::Float32, 2 }, offsetof(GrassVertex, UV) } } };
    }

    std::size_t GroundCover::Record(host::support::MemoryWatch& watch, const graphics::View& view, const black::GrassField& field, const std::array<float, 2>& light, const host::render::DrawCall& draw, host::render::BufferHandle indices, std::uint32_t length, std::int32_t offset)
    {
        using host::support::MemoryWatch;
        using namespace host::render;
        if (!field.VisibleCount || field.VisibleCount > slots.size() || field.Levels < 2 || !field.Lengths || !indices)
            return 0;
        // A byte selects the visible count. Reserve a fixed slice per slot so one change never moves the others.
        constexpr std::uint32_t Capacity = 256;
        if (!placements)
        {
            placements = recorder.CreateBuffer(Capacity * slots.size() * sizeof(std::uint32_t), BufferUsage::VertexStorage);
            if (!placements)
                return 0;
        }
        std::array<std::uint32_t, 64> order;
        std::size_t size = 0;
        for (std::uint32_t i = 0; i < field.VisibleCount; ++i)
        {
            const auto& visible = field.Visible[i];
            if (visible.Count && visible.Patch && *visible.Patch && std::isfinite(visible.Distance))
                order[size++] = i;
        }
        const auto sorted = std::span(order).first(size);
        std::ranges::sort(sorted, std::greater{}, [&](auto i)
        {
            return field.Visible[i].Distance;
        });

        Field uniforms;
        uniforms.Clip = view.Clip;
        uniforms.Wind = field.Wind;
        uniforms.Bend = field.Bend;
        uniforms.Lighting = { 0.5f * light[0], 0.5f * light[1], 0.f, 0.f };
        std::array<IndexedDraw, 64> sections;
        std::uint32_t used = 0;
        std::uint32_t runs = 0;
        for (const auto i : sorted)
        {
            const auto& visible = field.Visible[i];
            const auto& patch = **visible.Patch;
            // USA 0x1739C0 limits the prefix to one less than the number of levels.
            const auto count = std::min<std::uint32_t>(visible.Count, field.Levels - 1);
            const auto prefix = field.Lengths[count - 1];
            if (patch.Count < static_cast<std::int32_t>(count) || prefix < 3 || prefix > length)
                continue;
            const auto address = patch.Samples.GetAddress();
            const auto available = std::min(static_cast<std::uint32_t>(patch.Count), Capacity);
            const auto bytes = available * sizeof(std::uint32_t);
            if (address % 4 || address < MemoryWatch::PhysicalWindow || std::uint64_t(address) + bytes > MemoryWatch::PhysicalWindow + MemoryWatch::PhysicalSize)
                continue;
            auto& slot = slots[i];
            if (watch.IsChanged(address, bytes, slot.Range) || !slot.Bytes)
            {
                const auto data = std::as_bytes(std::span(patch.Samples.Get(), available));
                const auto hash = host::support::HashContents(data.data(), bytes);
                if (bytes != slot.Bytes || hash != slot.Hash)
                {
                    recorder.UpdateBuffer(placements, i * Capacity * sizeof(std::uint32_t), data);
                    slot.Bytes = bytes;
                    slot.Hash = hash;
                }
            }
            const auto& center = patch.Center;
            uniforms.Patches[used] = { { center[0], center[1], center[2], field.Radius }, visible.Coverage, 4.f / static_cast<float>(count), i * Capacity, count };
            if (runs && sections[runs - 1].Count == prefix)
                ++sections[runs - 1].InstanceCount;
            else
                sections[runs++] = { prefix, 1, 0, offset, used };
            ++used;
        }
        if (used)
        {
            auto call = draw;
            call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
            call.VertexStorage = placements;
            call.FragmentUniforms = { std::as_bytes(std::span(&view.Fog, 1)) };
            call.VertexUniforms = { std::as_bytes(std::span(&uniforms, 1)).first(offsetof(Field, Patches) + used * sizeof(Patch)) };
            recorder.Draw(call, { indices, std::span(sections).first(runs) });
        }
        return used;
    }
}
