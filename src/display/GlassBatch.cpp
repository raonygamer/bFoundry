#include <foundry/display/GlassBatch.hpp>

#include <foundry/display/Surface.hpp>
#include <foundry/host/support/ContentHash.hpp>

#include <algorithm>
#include <bit>
#include <cstring>

namespace foundry::display
{
    namespace
    {
        /// The largest signed 16-bit pane count needs 256 vectors of visibility bits.
        struct Parameters
        {
            graphics::Projection Clip;              ///< Camera projection.
            std::array<float, 3> Eye;               ///< World-space camera origin.
            std::uint32_t Reflective;               ///< Use the environment texture.
            std::array<float, 2> Right;             ///< Horizontal reflection axis.
            std::uint32_t Moving;                   ///< Use local positions and a pose.
            std::uint32_t Reserved;                 ///< Vector alignment.
            std::array<std::uint32_t, 1024> Intact; ///< One bit per pane.
        };

        /// @param bits Source mask in little-endian title order.
        /// @param count Number of valid bits.
        /// @return Intact count excluding padding bits.
        std::size_t Visible(const std::uint32_t* bits, std::uint32_t count) noexcept
        {
            std::size_t visible = 0;
            for (std::uint32_t i = 0; i < count / 32; ++i)
                visible += std::popcount(bits[i]);
            if (count % 32)
                visible += std::popcount(bits[count / 32] & ((1u << (count % 32)) - 1));
            return visible;
        }
    }

    GlassBatch::GlassBatch(host::render::Renderer& renderer, host::support::MemoryWatch& tracker) noexcept :
        recorder(renderer),
        watch(tracker)
    {
        static_assert(sizeof(Fragment) == 176 && offsetof(Parameters, Intact) == 96);
    }

    GlassBatch::~GlassBatch()
    {
        for (auto& [address, unit] : units)
            recorder.DestroyBuffer(unit.Buffer);
        recorder.DestroyBuffer(moving);
        recorder.DestroyBuffer(indices);
    }

    host::render::BufferHandle GlassBatch::Bind(const black::GlassUnit& group)
    {
        const auto address = group.Panes.GetAddress();
        const auto bytes = std::as_bytes(std::span(group.Panes.Get(), static_cast<std::size_t>(group.Count)));
        auto& unit = units[address];
        const bool fresh = unit.Size != bytes.size();
        if (fresh)
        {
            recorder.DestroyBuffer(unit.Buffer);
            unit = {};
            unit.Buffer = recorder.CreateBuffer(bytes.size(), host::render::BufferUsage::VertexStorage);
            if (!unit.Buffer)
                return {};
            unit.Size = bytes.size();
        }
        if (watch.IsChanged(address, bytes.size(), unit.Range))
        {
            const auto hash = host::support::HashContents(bytes.data(), bytes.size());
            if (fresh || unit.Hash != hash)
                recorder.UpdateBuffer(unit.Buffer, 0, bytes);
            unit.Hash = hash;
        }
        unit.Frame = recorder.GetFrameIndex();
        return unit.Buffer;
    }

    std::size_t GlassBatch::Record(MaterialImages& images, const black::Glass& list, const std::array<float, 3>& eye, const std::array<float, 2>& right, const graphics::View& view, const host::render::DrawCall& draw)
    {
        using namespace host::render;
        const auto frame = recorder.GetFrameIndex();
        std::erase_if(units, [&](const auto& entry)
        {
            if (frame - entry.second.Frame <= 1)
                return false;
            recorder.DestroyBuffer(entry.second.Buffer);
            return true;
        });
        if (!list.Materials.front().Texture && !list.Textures.front())
            return 0;
        if (!indices)
        {
            // USA 0x16B631 exchanges corners 2 and 3 for moving quads only.
            constexpr std::array<std::uint16_t, 12> Order = { 0, 1, 2, 0, 2, 3, 0, 1, 3, 0, 3, 2 };
            indices = recorder.CreateBuffer(sizeof(Order));
            if (!indices)
                return 0;
            recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Order)));
        }

        // Gather once in material order. All poses share one transfer before either pass draws.
        struct Group
        {
            std::array<IndexedDraw, 2> Ranges;
            std::size_t Count = 0;
        };

        std::array<std::array<Group, 12>, 2> ranges;
        std::array<const black::GlassShard*, 256> pending;
        std::uint32_t used = 0;
        for (std::uint32_t mode = 0; mode < ranges.size(); ++mode)
        {
            for (std::size_t i = 0; i < list.Textures.size() && list.Textures[i]; ++i)
            {
                auto& group = ranges[mode][i];
                std::uint32_t quads = 0;
                std::uint32_t triangles = 0;
                auto page = list.Heads[i];
                for (std::size_t j = 0; page && j < list.Pages.size(); ++j, page = page->Next)
                {
                    for (const auto shard : std::span(page->Shards).first(std::min<std::size_t>(page->Count, page->Shards.size())))
                    {
                        if (!shard || shard->Reflective != mode || used + quads + triangles >= fragments.size())
                            continue;
                        if (shard->Corners == 4)
                            fragments[used + quads++] = { shard->Shape, shard->Transform };
                        else if (shard->Corners == 3)
                            pending[triangles++] = shard.Get();
                    }
                }
                if (quads)
                    group.Ranges[group.Count++] = { 6, quads, 6, 0, used };
                used += quads;
                if (triangles)
                    group.Ranges[group.Count++] = { 3, triangles, 0, 0, used };
                for (std::uint32_t j = 0; j < triangles; ++j)
                    fragments[used++] = { pending[j]->Shape, pending[j]->Transform };
            }
        }
        if (used)
        {
            if (!moving)
                moving = recorder.CreateBuffer(sizeof(fragments), BufferUsage::VertexStorage);
            if (moving)
                recorder.UpdateBuffer(moving, 0, std::as_bytes(std::span(fragments).first(used)));
        }

        auto call = draw;
        call.Pipeline.PrimitiveTopology = Topology::Triangles;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        call.State.DepthTest = true;
        SetSurfaceState(call, 0x13);
        Parameters parameters = { view.Clip, eye, 0, right, 0, 0, {} };
        const auto uniforms = std::as_bytes(std::span(&parameters, 1));
        std::size_t total = 0;
        for (std::uint32_t mode = 0; mode < ranges.size(); ++mode)
        {
            parameters.Reflective = mode;
            parameters.Moving = 0;
            const auto fog = mode ? view.Fog : graphics::LinearFog{};
            call.FragmentUniforms = { std::as_bytes(std::span(&fog, 1)) };
            for (const auto& material : list.Materials)
            {
                if (!material.Texture)
                    break;
                call.Textures[0] = {};
                for (const auto group : std::span(material.Units).first(std::min<std::size_t>(material.Count, material.Units.size())))
                {
                    if (!group || group->Count <= 0 || !group->Intact || !group->Panes || ((group->Flags & 2) == 0) != (mode != 0))
                        continue;
                    const auto count = static_cast<std::uint32_t>(group->Count);
                    std::memcpy(parameters.Intact.data(), group->Intact.Get(), (count + 7) / 8);
                    const auto visible = Visible(parameters.Intact.data(), count);
                    if (!visible)
                        continue;
                    if (!call.Textures[0].Texture)
                        call.Textures[0] = images.Bind(material.Texture);
                    if (!call.Textures[0].Texture)
                        break;
                    call.VertexStorage = Bind(*group);
                    if (!call.VertexStorage)
                        continue;
                    call.VertexUniforms = { uniforms.first(offsetof(Parameters, Intact) + ((count + 127) / 128) * 16) };
                    const IndexedDraw range = { 6, count };
                    recorder.Draw(call, { indices, std::span(&range, 1) });
                    total += visible;
                }
            }
            if (!used || !moving)
                continue;
            parameters.Moving = 1;
            call.VertexStorage = moving;
            call.VertexUniforms = { uniforms.first(offsetof(Parameters, Intact)) };
            for (std::size_t i = 0; i < ranges[mode].size(); ++i)
            {
                const auto& group = ranges[mode][i];
                if (!group.Count)
                    continue;
                call.Textures[0] = images.Bind(list.Textures[i]);
                if (!call.Textures[0].Texture)
                    continue;
                const auto draws = std::span(group.Ranges).first(group.Count);
                recorder.Draw(call, { indices, draws });
                for (const auto& range : draws)
                    total += range.InstanceCount;
            }
        }
        return total;
    }
}
