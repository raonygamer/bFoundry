#include <foundry/display/TintFilter.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    void TintFilter::Update(black::ScreenTint& tint, const std::array<float, 3>& color) noexcept
    {
        const auto [low, high] = std::ranges::minmax(color);
        auto& layer = tint.Layers[0].Color;
        // 0x0C4290 extracts the hue. 0x0C4390 returns that hue at unit saturation and value.
        const float range = high - low;
        if (range > 0.f && high > 0.f)
        {
            for (std::size_t i = 0; i < color.size(); ++i)
                layer[i] = (color[i] - low) / range;
            layer[3] = std::min(0.25f, range / high);
        }
        else
            layer = { 1.f, 0.f, 0.f, 0.f };
        const float weight = tint.Override[3];
        if (weight > 1.f / 255.f)
            for (std::size_t i = 0; i < layer.size(); ++i)
                layer[i] += (tint.Override[i] - layer[i]) * weight;
    }

    bool TintFilter::Record(host::render::FrameSurface& surface, host::render::ShaderHandle shader, const black::ScreenTint& tint)
    {
        // Each original draw uses a byte colour constant, source alpha and either one or inverse source alpha.
        constexpr auto Channel = [](float value)
        {
            return std::round(std::clamp(value, 0.f, 1.f) * 255.f) / 255.f;
        };
        std::array<std::array<float, 4>, 2> parameters;
        bool active = false;
        for (std::size_t i = 0; i < parameters.size(); ++i)
        {
            const auto& layer = tint.Layers[i];
            const auto& color = layer.Color;
            if (!(color[3] >= 0.01f))
            {
                parameters[i] = { 0.f, 0.f, 0.f, 1.f };
                continue;
            }
            const float opacity = Channel(color[3]);
            parameters[i] = { Channel(color[0]) * opacity, Channel(color[1]) * opacity, Channel(color[2]) * opacity, layer.Additive ? 1.f : 1.f - opacity };
            active = true;
        }
        return !active || surface.ApplyFilter(shader, { std::as_bytes(std::span(parameters)) });
    }
}
