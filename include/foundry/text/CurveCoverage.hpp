#pragma once

#include <foundry/Export.hpp>

#include <runner/shader/nv2a/FragmentShaderTranslator.hpp>

namespace foundry::text
{
    // The material that draws a font's glyphs from a FontAtlas: the area of each glyph's
    // outline inside the output pixel, integrated over the pixel's footprint in the atlas's
    // texels, as alpha over white; artwork and empty texels read the bitmap as it is. Its
    // parameters: x, the AA strength less 1, which widens the footprint (0 and below sample
    // the pixel's centre); y, how far partial coverage steepens toward a smooth step.
    FOUNDRY_API runner::shader::ShaderValue writeCurveCoverage(runner::shader::ShaderWriter& writer, runner::shader::ShaderWriter::ID sampler, runner::shader::ShaderValue coordinates, runner::shader::ShaderValue parameters);
}
