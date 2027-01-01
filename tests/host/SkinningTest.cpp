#include "Check.hpp"

#include <foundry/display/Skinning.hpp>

namespace foundry::host::tests
{
    namespace
    {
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
