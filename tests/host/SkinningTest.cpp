#include "Check.hpp"

#include <foundry/black/Display.hpp>
#include <foundry/display/SceneView.hpp>
#include <foundry/display/Skinning.hpp>

namespace foundry::host::tests
{
    namespace
    {
        /// The title's homogeneous screen mapping inverts clip Y, including the translation term.
        const TestCase ViewProjection("Scene views snapshot the active camera and keep zero-to-one depth", []
        {
            black::Display source{};
            source.WorldToClip = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
            const auto view = display::SceneView(source, 7, { 640, 480 }, true);
            source.WorldToClip = {};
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
            RUNNER_CHECK(palette[0].Rows == expected);
            RUNNER_CHECK(palette[1].Rows == display::SceneTransform(skeleton[0]).Rows);
            remap[0] = 0;
            remap[1] = UINT32_MAX;
            RUNNER_CHECK(display::BuildSkinPalette(skeleton, -1, remap, bind, palette));
            RUNNER_CHECK(palette[0].Rows == expected);
            RUNNER_CHECK(palette[1].Rows == display::SceneTransform(skeleton[0]).Rows);
            remap[1] = UINT32_MAX - 1;
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, -1, remap, bind, palette));
            remap[1] = 2;
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, bind, palette));
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, std::span(bind).first(1), palette));
            RUNNER_CHECK(!display::BuildSkinPalette(skeleton, remap, bind, std::span(palette).first(1)));
            RUNNER_CHECK(palette[0].Rows == expected);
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
