#include <foundry/display/MuzzleSprite.hpp>

#include <foundry/black/Muzzle.hpp>
#include <foundry/display/Surface.hpp>

#include <cmath>
#include <numbers>

namespace foundry::display
{
    bool RecordMuzzleFlash(host::render::Renderer& recorder, MaterialImages& images, const black::MuzzleFlash& flash, const black::Character& player, const graphics::View& view, const host::render::DrawCall& draw)
    {
        if (flash.Stage >= 3 || !flash.Definition || !flash.Definition->Flash || !draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader)
            return false;
        const auto& profile = *flash.Definition->Flash;
        if (!profile.Textures[0] || flash.Variant >= profile.Textures.size())
            return false;
        const auto alpha = profile.Alpha[flash.Stage];
        const float size = 0.2f * profile.Size[flash.Stage];
        if (!alpha || size == 0.f || !player.Rig || !player.Rig->Bones)
            return false;

        // USA 0x16B305 selects the identity transform when the skeleton has no muzzle joint.
        constexpr black::MuzzleTransform Identity = { { 1 }, { 0, 1 }, { 0, 0, 1 }, {} };
        const auto& rig = *player.Rig;
        if (rig.Bones->Muzzle >= 0 && !rig.Muzzle)
            return false;
        const auto& pose = rig.Bones->Muzzle < 0 ? Identity : rig.Muzzle->World;
        auto call = draw;
        call.Textures[0] = images.Bind(profile.Textures[flash.Variant].As<const black::DrawTexture>());
        if (!call.Textures[0].Texture)
            return false;

        // USA 0x16B37C offsets the origin along the barrel before the local roll and scale.
        const auto weapon = player.Carried.Weapon;
        const float offset = weapon && weapon->Suppressed ? profile.SuppressorOffset : 0.f;
        const float angle = flash.Angle * (std::numbers::pi_v<float> / 180.f);
        const float cosine = size * std::cos(angle);
        const float sine = size * std::sin(angle);

        struct Parameters
        {
            graphics::Projection Clip;
            black::Vector4 Center;
            black::Vector4 Right;
            black::Vector4 Up;
            black::Vector4 Color;
        };

        static_assert(sizeof(Parameters) == 128);
        Parameters page = { view.Clip, { 0, 0, 0, 1 }, {}, {}, {} };
        for (std::size_t i = 0; i < 3; ++i)
        {
            page.Center[i] = pose.Position[i] + offset * pose.Forward[i];
            page.Right[i] = cosine * pose.Right[i] + sine * pose.Up[i];
            page.Up[i] = cosine * pose.Up[i] - sine * pose.Right[i];
            page.Color[i] = static_cast<float>((profile.Tint >> (16 - i * 8)) & 255) / 255.f;
        }
        page.Color[3] = static_cast<float>(alpha & 255) / 255.f;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        // USA 0x16B417 selects source alpha plus destination. 0x16B441 disables depth writes.
        SetSurfaceState(call, 0x15);
        call.VertexUniforms = { std::as_bytes(std::span(&page, 1)) };
        call.Count = 4;
        recorder.Draw(call);
        return true;
    }
}
