#include <foundry/display/DecalBatch.hpp>

#include <foundry/display/Skinning.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace foundry::display
{
    namespace
    {
        using black::DecalList;

        /// @param index Group in the original pool.
        /// @return Offset in marks for the three fixed partitions allocated by USA 0x1637F0.
        constexpr std::size_t Start(std::size_t index) noexcept
        {
            if (index < DecalList::WorldCount)
                return index * 256;
            index -= DecalList::WorldCount;
            if (index < DecalList::PropCount)
                return 2048 + index * 96;
            return 3200 + (index - DecalList::PropCount) * 32;
        }

        static_assert(Start(DecalList::GroupCount) == DecalList::Capacity);

        /// @param index Group in the original pool.
        /// @return Pose slot in the vertex uniform block.
        constexpr std::size_t PoseIndex(std::size_t index) noexcept
        {
            return index < DecalList::WorldCount ? 0 : index + 1 - DecalList::WorldCount;
        }
    }

    DecalBatch::DecalBatch(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
        static_assert(offsetof(Parameters, Poses) == 80 && sizeof(Parameters) == 1088);
    }

    DecalBatch::~DecalBatch()
    {
        recorder.DestroyBuffer(indices);
        recorder.DestroyBuffer(storage);
    }

    void DecalBatch::Begin(const std::array<float, 3>& eye, float scale) noexcept
    {
        for (auto& ring : rings)
            ring.Count = 0;
        // USA 0x15ADB7 scales a 40 metre range by the selected camera.
        const float range = 40.f * scale;
        const float inverse = range > 0.f ? 1.f / (range * range) : 0.f;
        parameters.Eye = { eye[0], eye[1], eye[2], std::isfinite(inverse) ? inverse : 0.f };
    }

    void DecalBatch::Collect(const DecalList& list, std::size_t index, const graphics::Affine& pose) noexcept
    {
        const auto& group = list.Groups[index];
        const auto start = Start(index);
        if (!group.Visible || !group.Count || group.First != start || group.Count > group.Capacity || group.Capacity != Start(index + 1) - start)
            return;
        auto& ring = rings[index];
        parameters.Poses[PoseIndex(index)] = pose;
        ring.Count = group.Count;

        // Compare the packed stream directly. The title can replace a single mark at any position
        // once a ring fills, even if its size and owner never change.
        const auto* source = list.Marks.data() + start;
        auto* previous = marks.data() + start;
        const auto common = std::min(ring.Known, group.Count);
        if (group.Count == common && std::memcmp(previous, source, common * sizeof(black::Decal)) == 0)
            return;
        std::uint16_t first = 0;
        while (first < common && std::memcmp(&previous[first], &source[first], sizeof(black::Decal)) == 0)
            ++first;
        auto end = group.Count;
        while (end > first && end <= common && std::memcmp(&previous[end - 1], &source[end - 1], sizeof(black::Decal)) == 0)
            --end;
        std::copy(source + first, source + end, previous + first);
        ring.First = ring.End ? std::min(first, ring.First) : first;
        ring.End = std::max(end, ring.End);
        ring.Known = std::max(ring.Known, group.Count);
    }

    void DecalBatch::CollectWorld(const DecalList& list) noexcept
    {
        for (std::size_t i = 0; i < DecalList::WorldCount; ++i)
            Collect(list, i, {});
    }

    void DecalBatch::CollectProps(const DecalList& list) noexcept
    {
        for (std::size_t i = DecalList::WorldCount; i < DecalList::WorldCount + DecalList::PropCount; ++i)
        {
            const auto& group = list.Groups[i];
            if (group.Visible && group.Count && group.Owner)
                Collect(list, i, SceneTransform(group.Owner->GetTransform()));
        }
    }

    void DecalBatch::CollectParts(const DecalList& list) noexcept
    {
        for (std::size_t i = DecalList::WorldCount + DecalList::PropCount; i < list.Groups.size(); ++i)
        {
            const auto& group = list.Groups[i];
            if (!group.Visible || !group.Count || !group.Owner)
                continue;
            const auto& prop = *group.Owner.As<const black::CompoundProp>();
            if (!prop.TransformIndices || group.Component >= prop.Count || group.Component >= prop.ShapeCount)
                continue;
            const auto index = prop.TransformIndices[group.Component];
            if (index == -1)
                Collect(list, i, SceneTransform(prop.UseRoot ? prop.Root : prop.Object.GetTransform()));
            else if (index >= 0 && prop.Transforms && prop.Object.Model && index < prop.Object.Model.As<const black::PropModel>()->TransformCount)
                Collect(list, i, SceneTransform(prop.Transforms[index]));
        }
    }

    std::size_t DecalBatch::Record(const graphics::View& view, const host::render::DrawCall& draw)
    {
        using namespace host::render;
        if (!parameters.Eye[3] || !draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader || !draw.Textures[0].Texture)
            return 0;
        std::array<IndexedDraw, DecalList::GroupCount> ranges;
        std::size_t used = 0;
        std::size_t total = 0;
        std::size_t poses = 0;
        for (std::size_t i = 0; i < rings.size(); ++i)
        {
            auto& ring = rings[i];
            if (!ring.Count)
                continue;
            if (!storage)
            {
                storage = recorder.CreateBuffer(sizeof(marks), BufferUsage::VertexStorage);
                if (!storage)
                    return 0;
            }
            const auto start = Start(i);
            if (ring.End)
            {
                const auto begin = start + ring.First;
                recorder.UpdateBuffer(storage, begin * sizeof(black::Decal), std::as_bytes(std::span(marks).subspan(begin, ring.End - ring.First)));
                ring.End = 0;
            }
            const auto slot = PoseIndex(i);
            poses = slot + 1;
            ranges[used++] = { 6, ring.Count, 0, static_cast<std::int32_t>(slot * 4), static_cast<std::uint32_t>(start) };
            total += ring.Count;
        }
        if (!used)
            return 0;
        if (!indices)
        {
            constexpr std::array<std::uint16_t, 6> Quad = { 0, 1, 2, 0, 2, 3 };
            indices = recorder.CreateBuffer(sizeof(Quad));
            if (!indices)
                return 0;
            recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Quad)));
        }
        parameters.Clip = view.Clip;
        auto call = draw;
        call.Pipeline.PrimitiveTopology = Topology::Triangles;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        call.State.DepthTest = true;
        call.State.DepthWrite = false;
        call.State.Cull = CullMode::None;
        // USA 0x15AC90 selects a constant polygon offset of -30 and source alpha blending.
        call.State.DepthBias = true;
        call.State.DepthBiasConstant = -30.f;
        auto& blend = call.Pipeline.Blend;
        blend.Enable = true;
        blend.SourceColor = blend.SourceAlpha = BlendFactor::SourceAlpha;
        blend.DestinationColor = blend.DestinationAlpha = BlendFactor::InverseSourceAlpha;
        call.VertexStorage = storage;
        call.VertexUniforms = { std::as_bytes(std::span(&parameters, 1)).first(offsetof(Parameters, Poses) + poses * sizeof(graphics::Affine)) };
        call.FragmentUniforms = { std::as_bytes(std::span(&view.Fog, 1)) };
        recorder.Draw(call, { indices, std::span(ranges).first(used) });
        return total;
    }
}
