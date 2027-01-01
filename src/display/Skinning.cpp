#include <foundry/display/Skinning.hpp>

#include <algorithm>
#include <cstddef>

namespace foundry::display
{
    graphics::Affine SceneTransform(const black::DrawTransform& transform) noexcept
    {
        graphics::Affine result;
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            for (std::size_t row = 0; row < 4; ++row)
                result.Rows[axis * 4 + row] = transform.Rows[row][axis];
        }
        return result;
    }

    bool BuildSkinPalette(std::span<const black::DrawTransform> skeleton, std::span<const std::uint32_t> remap, std::span<const black::DrawTransform> inverseBind, std::span<graphics::Affine> palette) noexcept
    {
        return BuildSkinPalette(skeleton, 0, remap, inverseBind, palette);
    }

    bool BuildSkinPalette(std::span<const black::DrawTransform> skeleton, std::int32_t first, std::span<const std::uint32_t> remap, std::span<const black::DrawTransform> inverseBind, std::span<graphics::Affine> palette) noexcept
    {
        const auto offset = [first](std::uint32_t joint)
        {
            return static_cast<std::size_t>(std::int64_t(static_cast<std::int32_t>(joint)) - first);
        };
        if (remap.size() != palette.size() || inverseBind.size() != palette.size())
            return false;
        if (std::ranges::any_of(remap, [&](auto joint)
        {
            return offset(joint) >= skeleton.size();
        }))
            return false;
        for (std::size_t i = 0; i < palette.size(); ++i)
        {
            const auto& animated = skeleton[offset(remap[i])].Rows;
            const auto& bind = inverseBind[i].Rows;
            auto& result = palette[i].Rows;
            for (std::size_t axis = 0; axis < 3; ++axis)
            {
                for (std::size_t row = 0; row < 4; ++row)
                    result[axis * 4 + row] = bind[row][0] * animated[0][axis] + bind[row][1] * animated[1][axis] + bind[row][2] * animated[2][axis];
                result[axis * 4 + 3] += animated[3][axis];
            }
        }
        return true;
    }

    void SetSkinLayout(host::render::PipelineDescription& pipeline) noexcept
    {
        using black::SkinVertex;
        using host::render::VertexComponent;
        pipeline.BindingCount = 1;
        pipeline.Bindings = { { { sizeof(SkinVertex) } } };
        pipeline.AttributeCount = 5;
        pipeline.Attributes = { { { 0, 0, { VertexComponent::Float32, 3 }, offsetof(SkinVertex, Position) },
                                  { 1, 0, { VertexComponent::UNorm8, 4 }, offsetof(SkinVertex, Weights) },
                                  { 2, 0, { VertexComponent::UInt32, 2 }, offsetof(SkinVertex, JointRows) },
                                  { 3, 0, { VertexComponent::UInt32, 1 }, offsetof(SkinVertex, Normal) },
                                  { 4, 0, { VertexComponent::Float32, 2 }, offsetof(SkinVertex, UV) } } };
    }
}
