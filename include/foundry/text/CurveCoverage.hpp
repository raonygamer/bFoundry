#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/shader/nv2a/FragmentShaderTranslator.hpp>

namespace foundry::text
{
    /// Writes the material that draws a font's glyphs from a FontAtlas.
    ///
    /// It outputs the area of each glyph's outline inside the output pixel's footprint in the
    /// atlas's texels, as alpha over white; artwork and empty texels read the bitmap as it is.
    /// Where the footprint is within the levels of the atlas's coverage tiles, it samples them,
    /// at the level of its size; finer, coarser, or without a widened quad, it integrates the
    /// glyph's curves across it.
    ///
    /// @param writer The shader being written.
    /// @param sampler The atlas's texture.
    /// @param coordinates The pixel's position in the atlas, in texels.
    /// @param parameters x, the AA strength less 1, which widens the footprint (0 and below
    ///        sample the pixel's centre); y, how far partial coverage steepens toward a smooth
    ///        step.
    /// @return The colour: white, with the coverage as alpha, or the atlas's texel.
    FOUNDRY_API foundry::host::shader::ShaderValue WriteCurveCoverage(foundry::host::shader::ShaderWriter& writer, foundry::host::shader::ShaderWriter::ID sampler, foundry::host::shader::ShaderValue coordinates, foundry::host::shader::ShaderValue parameters);
}
