#pragma once

#include <foundry/host/render/Renderer.hpp>
#include <runner/package/Path.hpp>

namespace foundry::graphics
{
    /// Load a precompiled program from a package during startup.
    /// @param recorder Shader owner.
    /// @param stage Stage of the packaged program.
    /// @param file SPIR-V module in the package.
    /// @return Empty handle for missing, truncated or oversized modules.
    FOUNDRY_API host::render::ShaderHandle LoadShader(host::render::Renderer& recorder, host::render::ShaderStage stage, const runner::package::Path& file);
}
