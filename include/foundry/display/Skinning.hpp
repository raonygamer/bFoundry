#pragma once

#include <foundry/black/DrawMesh.hpp>
#include <foundry/graphics/Scene.hpp>

#include <span>

namespace foundry::display
{
    /// Convert the four XYZ rows of a title transform to the scene's three affine rows.
    /// @param transform Title basis and translation, ignoring the fourth lane of each row.
    /// @return Transform for a column vector in the same coordinate system.
    FOUNDRY_API graphics::Affine SceneTransform(const black::DrawTransform& transform) noexcept;

    /// Construct a palette in the order used by the mesh without retaining any guest pointers.
    /// @note USA 0x16F420 selects each animated transform through the remap and composes it with
    ///       the corresponding inverse bind transform at 0x16F510. The final upload transposes XYZ.
    /// @param skeleton Animated source transforms in skeleton order.
    /// @param remap Source index per palette matrix.
    /// @param inverseBind One inverse bind transform per palette slot.
    /// @param palette Caller-owned destination with exactly one matrix per palette slot.
    /// @return False without writing on mismatched sizes or an invalid joint index.
    FOUNDRY_API bool BuildSkinPalette(std::span<const black::DrawTransform> skeleton, std::span<const std::uint32_t> remap, std::span<const black::DrawTransform> inverseBind, std::span<graphics::Affine> palette) noexcept;

    /// Set the native vertex input for the first-person skin shader without repacking the stream.
    /// @param pipeline Pipeline whose vertex attributes and bindings will be replaced.
    FOUNDRY_API void SetSkinLayout(host::render::PipelineDescription& pipeline) noexcept;
}
