#include <foundry/display/TracerBatch.hpp>

#include <foundry/display/Surface.hpp>

#include <algorithm>

namespace foundry::display
{
    TracerBatch::TracerBatch(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
        static_assert(offsetof(Parameters, Beams) == 64 && sizeof(Beam) == 32);
        static_assert(black::Tracers::Count >= black::Tracers::ExtraCount + 2);
    }

    TracerBatch::~TracerBatch()
    {
        recorder.DestroyBuffer(indices);
    }

    void TracerBatch::Reset(black::Tracers& list) noexcept
    {
        active.fill(false);
        list.Lifetime.fill(black::Tracers::Free);
        list.Kind.fill(-1);
        list.Active = list.Extended = 0;
        list.Vertices = 0;
    }

    void TracerBatch::Set(std::size_t slot, const black::Vector4& start, const black::Vector4& end, std::uint32_t kind, bool crossed) noexcept
    {
        if (slot >= segments.size())
            return;
        const auto count = black::Tracers::Count;
        active[slot] = (slot < count ? kind <= 1 : kind == 2) && (crossed == (slot != count));
        segments[slot] = { { start[0], start[1], start[2], static_cast<float>(kind) }, { end[0], end[1], end[2], 0.f } };
    }

    void TracerBatch::Advance(black::Tracers& list) noexcept
    {
        // USA 0x159CB9 decrements through zero to the free marker. The UV phase follows this timer.
        for (auto& lifetime : list.Lifetime)
            if (lifetime != black::Tracers::Free)
                --lifetime;
    }

    void TracerBatch::Consume(black::Tracers& list) noexcept
    {
        // USA 0x16B189 and 0x16B1CF consume the one-frame laser requests.
        list.Active = 0;
        list.Vertices = 0;
    }

    std::size_t TracerBatch::Record(MaterialImages& images, const black::Tracers& list, const graphics::View& view, const host::render::DrawCall& draw)
    {
        using namespace host::render;
        if (!draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader)
            return 0;
        Parameters page;
        page.Clip = view.Clip;
        std::size_t total = 0;
        for (std::uint32_t kind = 0; kind < list.Textures.size(); ++kind)
        {
            std::uint32_t count = 0;
            bool single = false;
            if (kind < 2)
            {
                // USA 0x16B09A retains the first sprite at zero, 0x16B0EC drops the second.
                for (std::size_t i = 0; i < list.Lifetime.size(); ++i)
                {
                    const auto ticks = list.Lifetime[i];
                    if (ticks > 3 || ticks < kind || !active[i] || list.Kind[i] != static_cast<std::int32_t>(kind))
                        continue;
                    auto& beam = page.Beams[count++];
                    beam = segments[i];
                    beam.End[3] = static_cast<float>(ticks);
                }
            }
            else
            {
                constexpr auto Sight = black::Tracers::Count;
                if (list.Active && active[Sight])
                {
                    single = true;
                    page.Beams[count++] = segments[Sight];
                    if (list.Extended && active[Sight + 1])
                        page.Beams[count++] = segments[Sight + 1];
                }
                const auto extras = list.Vertices > 0 ? static_cast<std::size_t>(list.Vertices) / 8 : 0;
                for (std::size_t i = 0; i < std::min(extras, black::Tracers::ExtraCount); ++i)
                    if (active[Sight + 2 + i])
                        page.Beams[count++] = segments[Sight + 2 + i];
            }
            if (!count)
                continue;
            auto call = draw;
            call.Textures[0] = images.Bind(list.Textures[kind]);
            if (!call.Textures[0].Texture)
                continue;
            if (!indices)
            {
                constexpr std::array<std::uint16_t, 12> Quads = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
                indices = recorder.CreateBuffer(sizeof(Quads));
                if (!indices)
                    return 0;
                recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Quads)));
            }
            call.Pipeline.PrimitiveTopology = Topology::Triangles;
            call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
            call.State.DepthTest = true;
            // Source alpha additive, double sided and no depth writes at USA 0x16AFFC through 0x16B077.
            SetSurfaceState(call, 0x15);
            call.VertexUniforms = { std::as_bytes(std::span(&page, 1)).first(offsetof(Parameters, Beams) + count * sizeof(Beam)) };
            std::array<IndexedDraw, 2> draws;
            std::size_t used = 0;
            // The single-plane path at USA 0x165615 skips the first of the two quads.
            if (single)
                draws[used++] = { 6, 1, 6 };
            const auto first = static_cast<std::uint32_t>(used);
            if (count > first)
                draws[used++] = { 12, count - first, 0, 0, first };
            recorder.Draw(call, { indices, std::span(draws).first(used) });
            total += count;
        }
        return total;
    }
}
