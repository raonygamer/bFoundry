#include <foundry/display/Surface.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    VolumeLighting VolumeLight(const black::LightVolume& volume, const black::DrawTransform& transform, const std::array<float, 3>& eye, const float* modulation) noexcept
    {
        VolumeLighting result = { volume.Face, volume.Edge, {}, volume.Range };
        // USA 0x16E91E inverts the rigid pose, then transforms the eye into the same basis as the packed normals.
        for (std::size_t i = 0; i < eye.size(); ++i)
            for (std::size_t j = 0; j < eye.size(); ++j)
                result.Eye[i] += (eye[j] - transform.Rows[3][j]) * transform.Rows[i][j];
        if (modulation)
        {
            float opacity = *modulation;
            // USA 0x16E960 encodes a signed blue offset in the whole part and opacity in the fraction.
            if (opacity < -0.1f)
            {
                const float shift = std::trunc(opacity);
                result.Face[2] = std::clamp(result.Face[2] + shift / 255.f, 0.f, 1.f);
                result.Face[1] = std::clamp(result.Face[1] + shift / 510.f, 0.f, 1.f);
                opacity = shift - opacity;
            }
            result.Face[3] *= opacity;
            result.Edge[3] *= opacity;
        }
        return result;
    }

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
        // USA 0x16F353 and 0x16EFA3 always modulate skinned meshes. Rigid surfaces test the sample flag.
        const bool modulate = lighting.Modulate || material.Kind == 5 || material.Kind == 7;
        for (std::size_t i = 0; i < lighting.Color.size(); ++i)
            result.Tint[i] = lighting.Color[i] * (0.5f * 0.003922f) * (modulate ? gain[i] : 1.f);
        result.Tint[3] = SurfaceCutoff(material.Flags);
        return result;
    }

    SurfaceLighting SkinLight(const SurfaceLighting& light, const black::DrawTransform& transform) noexcept
    {
        SurfaceLighting result = {};
        result.Tint = light.Tint;
        const auto& axes = transform.Rows;
        // Rotate the symmetric quadratic once per pose. Cross terms already contain both halves.
        for (std::size_t i = 0; i < 3; ++i)
        {
            const auto& axis = axes[i];
            const auto& next = axes[(i + 1) % 3];
            for (std::size_t j = 0; j < 3; ++j)
            {
                const auto k = (j + 1) % 3;
                result.Linear[i] += light.Linear[j] * axis[j];
                result.Square[i] += axis[j] * (light.Square[j] * axis[j] + light.Cross[j] * axis[k]);
                result.Cross[i] += 2.f * light.Square[j] * axis[j] * next[j] + light.Cross[j] * (axis[j] * next[k] + axis[k] * next[j]);
            }
        }
        // USA 0x164250 substitutes 1 - x*x - y*y for z*z before skinning. A blended normal can be shorter than one.
        result.Linear[3] = light.Linear[3] + result.Square[2];
        result.Square[0] -= result.Square[2];
        result.Square[1] -= result.Square[2];
        result.Square[2] = 0.f;
        return result;
    }

    SurfaceLighting WeaponLight(const SurfaceLighting& light, const black::DrawTransform& transform, bool firing) noexcept
    {
        auto result = SkinLight(light, transform);
        if (firing)
        {
            // USA 0x16EFF0 through 0x16F026 raise X, Z and XZ in the local frame.
            result.Linear[0] += 0.5f;
            result.Linear[2] += 1.25f;
            result.Cross[2] += 1.25f;
        }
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
