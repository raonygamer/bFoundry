#pragma once

#include <brunner/shader/nv2a/FragmentShaderTranslator.hpp>

namespace blackout::text
{
    // The material that draws a font's glyphs from a FontAtlas: the area of each glyph's
    // outline inside the output pixel, integrated over the pixel's footprint in the atlas's
    // texels, as alpha over white; artwork and empty texels read the bitmap as it is. Its
    // parameters: x, the AA strength less 1, which widens the footprint (0 and below sample
    // the pixel's centre); y, how far partial coverage steepens toward a smooth step.
    brunner::shader::ShaderValue writeCurveCoverage(brunner::shader::ShaderWriter& writer, brunner::shader::ShaderWriter::ID sampler, brunner::shader::ShaderValue coordinates, brunner::shader::ShaderValue parameters);
}
