#include <foundry/display/Surface.hpp>

namespace foundry::display
{
    SurfaceLighting SurfaceLight(const black::DrawMaterial& material, const black::DrawLighting* sample, const std::array<float, 4>& gain) noexcept
    {
        // USA 0x16EE3E and 0x16F2F0 select the sample at 0x2A7DFC and white at 0x2888D8.
        constexpr black::DrawLighting Default = { { 48, 37, 5, -13, -8, 1, -10, -8, 3 }, { 255, 255, 255 }, 0 };
        const auto& lighting = sample ? *sample : Default;
        const auto& l = lighting.Coefficients;
        // USA 0x164250 forms a symmetric matrix. Combine its off-diagonal pairs once per draw.
        constexpr float First = 2.f * 0.511664f / 128.f;
        constexpr float Second = 0.429043f / 128.f;
        SurfaceLighting result = {};
        result.Linear = { First * l[3], First * l[1], First * l[2], (0.886227f * l[0] - 0.247705f * l[6]) / 128.f };
        result.Square = { Second * l[8], -Second * l[8], (0.743125f / 128.f) * l[6], 0.f };
        result.Cross = { 2.f * Second * l[4], 2.f * Second * l[5], 2.f * Second * l[7], 0.f };
        // USA 0x16F353 always modulates characters. Rigid surfaces test the sample flag at 0x16EDE3.
        const bool modulate = lighting.Modulate || material.Kind == 5;
        for (std::size_t i = 0; i < lighting.Color.size(); ++i)
            result.Tint[i] = lighting.Color[i] * (0.5f * 0.003922f) * (modulate ? gain[i] : 1.f);
        result.Tint[3] = SurfaceCutoff(material.Flags);
        return result;
    }

    void SetSurfaceState(host::render::DrawCall& draw, std::uint8_t flags) noexcept
    {
        using namespace host::render;
        // USA 0x172EB0 selects depth writes and clockwise face rejection before material dispatch.
        draw.State.DepthWrite = !(flags & 1);
        draw.State.Cull = flags & 0x10 ? CullMode::None : CullMode::Back;
        auto& blend = draw.Pipeline.Blend;
        blend = {};
        const auto mode = flags & 0xE;
        if (mode != 2 && mode != 4 && mode != 8)
            return;
        blend.Enable = true;
        blend.SourceColor = blend.SourceAlpha = BlendFactor::SourceAlpha;
        blend.DestinationColor = blend.DestinationAlpha = mode == 2 ? BlendFactor::InverseSourceAlpha : BlendFactor::One;
        if (mode == 8)
            blend.ColorOperation = blend.AlphaOperation = BlendOperation::ReverseSubtract;
    }
}
