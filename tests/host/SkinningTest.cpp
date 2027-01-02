#include "Check.hpp"

#include <foundry/black/Display.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>
#include <foundry/display/Surface.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace foundry::host::tests
{
    namespace
    {
        /// Reference the extended-precision remainder independently of the fixed-point calculation.
        const TestCase DetailMotion("World detail scroll follows the signed rate over the full title clock", []
        {
            for (const auto frame : { 0u, 1u, 37u, 100u, 101u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu })
                for (int rate = -128; rate <= 127; ++rate)
                {
                    const auto phase = std::fmod(static_cast<long double>(frame) * rate * 0.01f, 1.L);
                    const auto offset = display::WorldScroll(static_cast<std::int8_t>(rate), frame);
                    // MSVC long double has the precision of double. Compare periodic values at the wrap.
                    RUNNER_CHECK(std::abs(std::remainder(offset - phase, 1.L)) < 0.000001L);
                }
        });

        /// Material constants captured before USA 0x16EA43, with and without a colour override.
        const TestCase Volume("Light volumes use the local eye and preserve packed colour and opacity", []
        {
            black::LightVolume volume = {};
            volume.Face = { 1, 1, 1, 0.4f };
            volume.Edge = { 1, 1, 0.75f, 0.1f };
            volume.Range = 50.f;
            black::DrawTransform pose = {};
            pose.Rows[0] = { -0.00174479f, 0, -0.99999845f };
            pose.Rows[1] = { 0, 1, 0 };
            pose.Rows[2] = { 0.99999845f, 0, -0.00174479f };
            pose.Rows[3] = { -88.604034f, 3.6309216f, 32.038883f };
            constexpr std::array Eye = { -72.4f, -2.2484195f, 33.92f };
            auto result = display::VolumeLight(volume, pose, Eye, nullptr);
            RUNNER_CHECK(std::abs(result.Eye[0] + 1.909386f) < 0.00001f && std::abs(result.Eye[1] + 5.879341f) < 0.00001f && std::abs(result.Eye[2] - 16.200727f) < 0.00001f);
            RUNNER_CHECK(result.Range == 50.f && result.Face == volume.Face && result.Edge == volume.Edge);
            float value = -255.5f;
            result = display::VolumeLight(volume, pose, Eye, &value);
            RUNNER_CHECK(result.Face[1] == 0.5f && result.Face[2] == 0.f && result.Face[3] == 0.2f && result.Edge[3] == 0.05f);
            value = 0.25f;
            result = display::VolumeLight(volume, pose, Eye, &value);
            RUNNER_CHECK(result.Face[2] == 1.f && result.Face[3] == 0.1f && result.Edge[3] == 0.025f);
        });

        /// Measured Veblensk character inputs and the equivalent polynomial in its local basis.
        const TestCase Irradiance("Native surface light preserves the title's rotated irradiance", []
        {
            const black::DrawLighting sample = { { 72, 37, 8, 33, 37, 15, -30, 8, 6 }, { 241, 254, 253 }, 1 };
            const std::array gain = { 1.27f, 1.3f, 1.5f, 1.f };
            const auto light = display::SurfaceLight({ .Kind = 5 }, &sample, gain);
            const auto evaluate = [&](float x, float y, float z)
            {
                const std::array n = { -0.612709f * x + 0.790309f * z, y, -0.790309f * x - 0.612709f * z };
                float result = light.Linear[3];
                for (std::size_t i = 0; i < n.size(); ++i)
                    result += n[i] * (light.Linear[i] + light.Square[i] * n[i] + light.Cross[i] * n[(i + 1) % n.size()]);
                return result;
            };
            RUNNER_CHECK(std::abs(evaluate(1, 0, 0) - (0.477765f + 0.003529f - 0.212196f)) < 0.00001f);
            RUNNER_CHECK(std::abs(evaluate(0, 1, 0) - (0.477765f + 0.058682f + 0.295806f)) < 0.00001f);
            RUNNER_CHECK(std::abs(evaluate(0, 0, 1) - (0.477765f + 0.169317f)) < 0.00001f);
            RUNNER_CHECK(std::abs(evaluate(0.6f, 0.8f, 0) - (0.477765f + 0.36f * 0.003529f + 0.64f * 0.058682f - 0.48f * 0.231448f - 0.6f * 0.212196f + 0.8f * 0.295806f)) < 0.00001f);
            RUNNER_CHECK(std::abs(light.Tint[0] - 0.600203f) < 0.00001f && light.Tint[3] < 0.f);
            const black::DrawTransform transform = { { { { -0.612709f, 0.f, -0.790309f, 0.f },
                                                         { 0.f, 1.f, 0.f, 0.f },
                                                         { 0.790309f, 0.f, -0.612709f, 0.f },
                                                         { 0.f, 0.f, 0.f, 1.f } } } };
            const auto local = display::SkinLight(light, transform);
            RUNNER_CHECK(std::abs(local.Linear[3] - 0.477765f) < 0.00001f);
            RUNNER_CHECK(std::abs(local.Linear[0] + 0.212196f) < 0.00001f);
            RUNNER_CHECK(std::abs(local.Square[0] - 0.003529f) < 0.00001f && local.Square[2] == 0.f);
            RUNNER_CHECK(std::abs(local.Cross[0] + 0.231448f) < 0.00001f);
            const auto neutral = display::SurfaceLight({ .Kind = 2, .Flags = 0x22 }, nullptr, gain);
            RUNNER_CHECK(std::abs(neutral.Tint[0] - 0.500055f) < 0.00001f && neutral.Tint[3] == 128.f / 255.f);
        });

        /// USA 0x173279 during a Veblensk pistol shot. The frame is shared by both skin meshes.
        const TestCase WeaponIrradiance("Weapon light reproduces the captured diffuse and muzzle coefficients", []
        {
            const black::DrawLighting sample = { { 80, 54, 19, 20, 27, 32, -30, 17, -21 }, { 239, 252, 255 }, 0 };
            const auto world = display::SurfaceLight({ .Kind = 7 }, &sample, { 1.27f, 1.3f, 1.5f, 1.f });
            black::DrawTransform pose = {};
            pose.Rows[0] = { 0.3809252f, 0.f, 0.9246058f };
            pose.Rows[1] = { 0.0242026f, 0.9996574f, -0.0099711f };
            pose.Rows[2] = { -0.924289f, 0.0261761f, 0.3807947f };
            pose.Rows[3] = { -72.4f, -2.24842f, 33.92f };
            const auto light = display::WeaponLight(world, pose, true);
            RUNNER_CHECK(std::abs(light.Tint[0] - 0.59522235f) < 0.00001f && std::abs(light.Tint[2] - 0.7500825f) < 0.00001f);
            RUNNER_CHECK(std::abs(light.Linear[0] - 0.7013559f) < 0.00001f && std::abs(light.Linear[1] - 0.43392378f) < 0.00001f);
            RUNNER_CHECK(std::abs(light.Linear[2] - 1.1713543f) < 0.00001f && std::abs(light.Linear[3] - 0.48425338f) < 0.00001f);
            RUNNER_CHECK(std::abs(light.Square[0] - 0.00872234f) < 0.00001f && std::abs(light.Square[1] - 0.20019093f) < 0.00001f && light.Square[2] == 0.f);
            RUNNER_CHECK(std::abs(light.Cross[0] - 0.27123564f) < 0.00001f && std::abs(light.Cross[1] + 0.07526563f) < 0.00001f && std::abs(light.Cross[2] - 1.1030545f) < 0.00001f);
            const auto idle = display::WeaponLight(world, pose, false);
            RUNNER_CHECK(std::abs(idle.Linear[0] - 0.2013559f) < 0.00001f && std::abs(idle.Linear[2] + 0.0786457f) < 0.00001f);
            RUNNER_CHECK(std::abs(idle.Cross[2] + 0.1469455f) < 0.00001f);
        });

        /// All material state must be replaced when a draw template changes owners.
        const TestCase SurfaceModes("Translucent surface state cannot leak into the next strip", []
        {
            render::DrawCall draw;
            const auto& blend = draw.Pipeline.Blend;
            display::SetSurfaceState(draw, 0x19);
            RUNNER_CHECK(!draw.State.DepthWrite && draw.State.Cull == render::CullMode::None);
            RUNNER_CHECK(blend.Enable && blend.ColorOperation == render::BlendOperation::ReverseSubtract);
            display::SetSurfaceState(draw, 4);
            RUNNER_CHECK(blend.Enable && blend.ColorOperation == render::BlendOperation::Add && blend.DestinationColor == render::BlendFactor::One);
            display::SetSurfaceState(draw, 0x22);
            RUNNER_CHECK(draw.State.DepthWrite && draw.State.Cull == render::CullMode::Back);
            RUNNER_CHECK(blend.Enable && blend.SourceColor == render::BlendFactor::SourceAlpha && blend.DestinationColor == render::BlendFactor::InverseSourceAlpha);
            display::SetSurfaceState(draw, 0);
            RUNNER_CHECK(blend == render::BlendState{});
        });

        /// USA 0x16FAB0 selected the 1 to 361 distance interval at the Veblensk camera.
        const TestCase SceneAtmosphere("Linear fog saturates at the title distance and follows relative views", []
        {
            const std::array color = { 240.f / 255.f, 1.f, 1.f };
            const auto fog = display::SceneFog(100.f, color, 0.275f);
            RUNNER_CHECK(fog.Color == color && fog.Opacity == 0.275f && fog.Start == 1.f);
            RUNNER_CHECK(std::abs(fog.Rate * 360.f - 1.f) < 0.00001f);
            RUNNER_CHECK(std::abs(fog.Rate * (100.f - fog.Start) - fog.Opacity) < 0.00001f);
            const graphics::View view = { .Fog = fog };
            const auto local = view.RelativeTo({});
            RUNNER_CHECK(local.Fog.Color == color && local.Fog.Rate == fog.Rate);
            RUNNER_CHECK(display::SceneFog(0.f, color, 1.f).Opacity == 0.f);
            RUNNER_CHECK(display::SceneFog(100.f, color, 0.f).Opacity == 0.f);
            RUNNER_CHECK(display::SceneFog(100.f, color, std::numeric_limits<float>::infinity()).Opacity == 0.f);
        });

        /// The title's homogeneous screen mapping inverts clip Y, including the translation term.
        const TestCase ViewProjection("Scene views snapshot the active camera and keep zero-to-one depth", []
        {
            black::Display source{};
            source.View.WorldToClip = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
            const auto view = display::SceneView(source, 7, { 640, 480 }, true);
            source.View.WorldToClip = {};
            const graphics::Projection expected = { 1, -2, 3, 4, 5, -6, 7, 8, 9, -10, 11, 12, 13, -14, 15, 16 };
            RUNNER_CHECK(view.Clip == expected);
            const graphics::Affine parent = { .Rows = { 0, -1, 0, 2, 1, 0, 0, 3, 0, 0, 1, 4 } };
            const auto local = view.RelativeTo(parent);
            const graphics::Projection product = { 5, -6, 7, 8, -1, 2, -3, -4, 9, -10, 11, 12, 66, -76, 86, 96 };
            RUNNER_CHECK(local.Clip == product);
            RUNNER_CHECK(local.ID == view.ID && local.Cut && local.Size == view.Size);
            RUNNER_CHECK(view.ID == 7 && view.Size.Width == 640 && view.Size.Height == 480 && view.Cut);
        });

        /// A noncommuting bind correction distinguishes composition order. Fourth lanes are metadata.
        const TestCase SkinComposition("Native palettes remap joints and compose the title's affine transforms", []
        {
            const black::DrawTransform bind[] = {
                { .Rows = { { { 1, 0, 0, 42 }, { 0, 1, 0, 42 }, { 0, 0, 1, 42 }, { 2, 3, 4, 42 } } } },
                { .Rows = { { { 1, 0, 0, 42 }, { 0, 1, 0, 42 }, { 0, 0, 1, 42 }, { 0, 0, 0, 42 } } } }
            };
            const black::DrawTransform skeleton[] = {
                { .Rows = { { { 1, 0, 0, -7 }, { 0, 1, 0, -7 }, { 0, 0, 1, -7 }, { 4, 5, 6, -7 } } } },
                { .Rows = { { { 0, 1, 0, -7 }, { -1, 0, 0, -7 }, { 0, 0, 1, -7 }, { 5, 6, 7, -7 } } } }
            };
            std::uint32_t remap[] = { 1, 0 };
            graphics::Affine palette[2];
            RUNNER_CHECK(display::BuildSkinPalette(skeleton, remap, bind, palette));
            const std::array<float, 12> expected = { 0, -1, 0, 2, 1, 0, 0, 8, 0, 0, 1, 11 };
            RUNNER_CHECK(std::ranges::equal(palette[0].Rows, expected));
            RUNNER_CHECK(std::ranges::equal(palette[1].Rows, display::SceneTransform(skeleton[0]).Rows));
            remap[0] = 0;
            remap[1] = UINT32_MAX;
            RUNNER_CHECK(display::BuildSkinPalette(skeleton, -1, remap, bind, palette));
            RUNNER_CHECK(std::ranges::equal(palette[0].Rows, expected));
            RUNNER_CHECK(std::ranges::equal(palette[1].Rows, display::SceneTransform(skeleton[0]).Rows));
            remap[1] = UINT32_MAX - 1;
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, -1, remap, bind, palette));
            remap[1] = 2;
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, bind, palette));
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, std::span(bind).first(1), palette));
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, bind, std::span(palette).first(1)));
            RUNNER_CHECK(std::ranges::equal(palette[0].Rows, expected));
        });

        /// The packed data must be consumed in place, with no stale bindings left from a prior layout.
        const TestCase SkinInputs("Skin input keeps the original stream stride, weights and row offsets", []
        {
            render::PipelineDescription pipeline;
            pipeline.Bindings[1].Stride = 1;
            pipeline.Attributes[6].Offset = 1;
            pipeline.PrimitiveTopology = render::Topology::TriangleStrip;
            display::SetSkinLayout(pipeline);
            RUNNER_CHECK(pipeline.BindingCount == 1 && pipeline.Bindings[0].Stride == 36 && pipeline.Bindings[1].Stride == 0);
            RUNNER_CHECK(pipeline.AttributeCount == 5 && pipeline.Attributes[6].Offset == 0);
            RUNNER_CHECK(pipeline.Attributes[1].Format.Type == render::VertexComponent::UNorm8 && pipeline.Attributes[1].Offset == 12);
            RUNNER_CHECK(pipeline.Attributes[2].Format.Type == render::VertexComponent::UInt32 && pipeline.Attributes[2].Format.Count == 2);
            RUNNER_CHECK(pipeline.Attributes[2].Offset == 16 && pipeline.Attributes[3].Offset == 24 && pipeline.Attributes[4].Offset == 28);
            RUNNER_CHECK(pipeline.PrimitiveTopology == render::Topology::TriangleStrip);
        });
    }
}
