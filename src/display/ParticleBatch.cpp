#include <foundry/display/ParticleBatch.hpp>

#include <foundry/display/FieldOfView.hpp>
#include <foundry/display/Surface.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace foundry::display
{
    ParticleBatch::ParticleBatch(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    ParticleBatch::~ParticleBatch()
    {
        recorder.DestroyBuffer(indices);
    }

    void ParticleBatch::Consume(black::ParticleQueues& queues, bool secondary) noexcept
    {
        // USA 0x175D9B returns ownership of each list without changing any simulation blocks.
        for (std::size_t i = secondary ? 3 : 0; i < (secondary ? 4 : 3); ++i)
            queues.Counts[i] = -1;
    }

    void ParticleBatch::Prepare(const black::ParticleStyle& style, const black::ParticleView& camera, const graphics::Projection& eye, float distanceScale) noexcept
    {
        page.Colors = style.Colors;
        page.Light = style.Light;
        float length = 0;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const float component = eye[i] * style.Direction[0] + eye[i + 4] * style.Direction[1] + eye[i + 8] * style.Direction[2];
            page.LightTime[i] = component;
            length += component * component;
        }
        if (length > 0.f)
        {
            const float inverse = 1.f / std::sqrt(length);
            for (std::size_t i = 0; i < 3; ++i)
                page.LightTime[i] *= inverse;
        }
        page.Motion = { style.Gravity, style.Speed, style.Cruise, style.TravelTime };
        page.Curve = { style.Acceleration, style.TravelOffset, 1.f / style.Lifetime, style.Transition };
        page.Spin = style.Spin;
        page.Size = { style.Diameters[0], style.Diameters[1], style.Diameters[2], style.Phase };
        page.Slope = { style.Slope[0], style.Slope[1], style.Cutoff, static_cast<float>(style.Mode) };

        // USA 0x16DF38 scales each endpoint before clipping the outer limits to the camera.
        const float nearLimit = std::max(camera.Near, style.Distances[0] * distanceScale);
        const float farLimit = std::min(camera.Far, style.Distances[1] * distanceScale);
        const float rise = style.Distances[2] * distanceScale - nearLimit;
        const float fall = farLimit - style.Distances[3] * distanceScale;
        page.Depth = { nearLimit, farLimit, rise == 0.f ? 0.f : 1.f / rise, fall == 0.f ? 0.f : 1.f / fall };
        const float half = style.Flags & 4 ? std::numbers::sqrt2_v<float> * 0.5f : 0.5f;
        page.Scale = { camera.Scale[0] * half, camera.Scale[1] * half, camera.Window[0], camera.Window[1] };
        page.Bounds = { style.Minimum * half, style.Maximum * half, style.Maximum * half * camera.Scale[1] / camera.Scale[0], style.Flags & 8 ? 1.f : 0.f };
    }

    std::size_t ParticleBatch::Record(MaterialImages& images, const black::ParticleQueues& queues, bool secondary, float now, const black::ParticleView& camera, const graphics::Projection& eye, const graphics::View& view, const host::render::DrawCall& draw)
    {
        std::size_t total = 0;
        for (std::size_t i = secondary ? 3 : 0; i < (secondary ? 4 : 3); ++i)
            total += RecordList(images, queues, i, now, camera, eye, view, draw);
        return total;
    }

    std::size_t ParticleBatch::RecordList(MaterialImages& images, const black::ParticleQueues& queues, std::size_t index, float now, const black::ParticleView& camera, const graphics::Projection& eye, const graphics::View& view, const host::render::DrawCall& draw)
    {
        if (index >= queues.Groups.size())
            return 0;
        const auto count = queues.Counts[index];
        if (count <= 0 || static_cast<std::size_t>(count) > queues.Groups[index].size())
            return 0;
        using namespace host::render;
        if (!draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader || !(camera.Scale[0] > 0.f))
            return 0;
        if (!indices)
        {
            static constexpr std::array<std::uint16_t, 6> Quad = { 0, 1, 2, 0, 2, 3 };
            indices = recorder.CreateBuffer(sizeof(Quad));
            if (!indices)
                return 0;
            recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Quad)));
        }
        auto call = draw;
        call.Pipeline.PrimitiveTopology = Topology::Triangles;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        call.State.DepthTest = true;
        page.Clip = view.Clip;
        page.LightTime[3] = now;
        const float distanceScale = ParticleDistanceScale(camera.FieldOfView, camera.Scale[0]);
        std::size_t total = 0;
        std::uint32_t used = 0;
        const auto flush = [&]
        {
            if (!used)
                return;
            const IndexedDraw range = { 6, used };
            call.VertexUniforms = { std::as_bytes(std::span(&page, 1)).first(offsetof(Page, Seeds) + used * sizeof(black::ParticleSeed)) };
            recorder.Draw(call, { indices, std::span(&range, 1) });
            total += used;
            used = 0;
        };

        for (const auto group : std::span(queues.Groups[index]).first(count))
        {
            if (!group || !group->Style)
                continue;
            const auto& style = *group->Style;
            if (style.Mode > 7 || style.Blend > 2 || !(style.Lifetime > 0.f))
                continue;
            bool bound = false;
            for (auto block = group->Head; block; block = block->Next)
            {
                if (!block->Seeds)
                    continue;
                for (const auto& seed : std::span(block->Seeds.Get(), block->Count))
                {
                    const float age = now - seed.Origin[3];
                    if (!(age > 0.f && age < style.Lifetime))
                        continue;
                    if (!bound)
                    {
                        Prepare(style, camera, eye, distanceScale);
                        SetSurfaceState(call, static_cast<std::uint8_t>(0x10 | (2U << style.Blend) | (~style.Flags & 1)));
                        call.Textures[0] = images.Bind(style.Texture);
                        bound = true;
                    }
                    page.Seeds[used] = seed;
                    if (++used == page.Seeds.size())
                        flush();
                }
            }
            flush();
        }
        return total;
    }
}
