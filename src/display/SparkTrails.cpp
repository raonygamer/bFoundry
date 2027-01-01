#include <foundry/display/SparkTrails.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    SparkTrails::SparkTrails(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    SparkTrails::~SparkTrails()
    {
        recorder.DestroyBuffer(indices);
    }

    void SparkTrails::Sample(const graphics::Projection& eye, float time, float delta, bool frozen, bool reset) noexcept
    {
        auto& history = page.History;
        minimumAge = 2.f * delta;
        if (!sampled || reset || time < history.front().Time)
        {
            sampled = true;
            for (auto& camera : history)
            {
                camera = { eye, time };
                time -= delta;
            }
            return;
        }
        if (frozen)
            return;

        // USA 0x16D9C0 limits history sampling while allowing the current endpoint to move every frame.
        if (time > history.front().Time && time - history[1].Time >= 1.f / 96.f)
        {
            std::move_backward(history.begin(), history.end() - 1, history.end());
            // 0x16DCA5 keeps recent segments in the same camera to suppress streaks during camera motion.
            for (std::size_t i = 1; i < 8; ++i)
                history[i].Eye = eye;
        }
        history.front() = { eye, time };
    }

    std::size_t SparkTrails::Record(MaterialImages& images, const graphics::View& view, const graphics::Projection& projection, std::span<const black::SparkEmitter> emitters, const host::render::DrawCall& draw)
    {
        using namespace host::render;
        if (!sampled || !draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader || emitters.empty())
            return 0;
        if (!indices)
        {
            static constexpr auto Quads = []
            {
                std::array<std::uint16_t, 31 * 6> result = {};
                constexpr std::array Corners = { 0, 1, 2, 0, 2, 3 };
                for (std::size_t i = 0; i < result.size(); ++i)
                    result[i] = static_cast<std::uint16_t>(4 * (i / 6) + Corners[i % 6]);
                return result;
            }();
            indices = recorder.CreateBuffer(sizeof(Quads));
            if (!indices)
                return 0;
            recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Quads)));
        }

        page.Clip = projection;
        for (std::size_t i = 1; i < page.Clip.size(); i += 4)
            page.Clip[i] = -page.Clip[i];
        auto call = draw;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        std::array<IndexedDraw, std::tuple_size_v<decltype(page.Particles)>> ranges;
        std::uint32_t runs = 0;
        std::uint32_t used = 0;
        std::size_t total = 0;
        const auto flush = [&]
        {
            if (!used)
                return;
            call.VertexUniforms = { std::as_bytes(std::span(&page, 1)).first(offsetof(Page, Particles) + used * sizeof(Trail)) };
            recorder.Draw(call, { indices, std::span(ranges).first(runs) });
            total += used;
            used = runs = 0;
        };

        const auto& history = page.History;
        const float now = history[0].Time;
        bjit::guest::Address bound = 0;
        for (const auto& emitter : emitters)
        {
            if (!emitter.Definition || !emitter.Texture)
                continue;
            const auto& effect = *emitter.Definition;
            std::uint32_t segments = 0;
            while (segments + 1 < history.size() && now - history[segments].Time < effect.Duration && history[segments].Time > history[segments + 1].Time)
                ++segments;
            if (!segments)
                continue;

            for (std::size_t i = 0; i < emitter.Layers.size(); ++i)
            {
                const auto& layer = emitter.Layers[i];
                if (!layer.Groups || layer.Count < 4 || now - layer.LastSpawn >= layer.Lifetime)
                    continue;
                if (bound != emitter.Texture.GetAddress())
                {
                    flush();
                    bound = emitter.Texture.GetAddress();
                    auto& texture = call.Textures[0];
                    texture = images.Bind(emitter.Texture);
                    texture.Sampler.U = texture.Sampler.V = AddressMode::ClampToEdge;
                }
                if (!call.Textures[0].Texture)
                    break;

                auto tint = effect.Tints[i];
                for (std::size_t c = 0; c < 3; ++c)
                    tint[c] = std::floor(255.f * std::clamp(tint[c] * tint[3], 0.f, 1.f)) / 255.f;
                for (const auto& group : std::span(layer.Groups.Get(), layer.Count / 4))
                {
                    for (std::size_t slot = 0; slot < group.Birth.size(); ++slot)
                    {
                        // Ages decrease monotonically into the past. An expired head can still have a visible tail.
                        const auto birth = group.Birth[slot];
                        if (now - birth <= minimumAge || history[segments - 1].Time - birth >= layer.Lifetime)
                            continue;
                        std::uint32_t first = 0;
                        while (first < segments && history[first].Time - birth >= layer.Lifetime)
                            ++first;
                        auto end = first;
                        while (end < segments && history[end].Time - birth > minimumAge)
                            ++end;
                        if (first == end)
                            continue;

                        tint[3] = birth;
                        page.Particles[used] = { group.Particles[slot], tint, effect.UV, { 0.5f * effect.Gravity, effect.HalfWidth, 1.f / effect.Duration, 0.f } };
                        const auto count = 6 * (end - first);
                        if (runs && ranges[runs - 1].Count == count && ranges[runs - 1].FirstIndex == 6 * first)
                            ++ranges[runs - 1].InstanceCount;
                        else
                            ranges[runs++] = { count, 1, 6 * first, 0, used };
                        if (++used == page.Particles.size())
                            flush();
                    }
                }
            }
        }
        flush();
        return total;
    }
}
