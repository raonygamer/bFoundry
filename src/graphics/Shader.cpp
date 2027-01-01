#include <foundry/graphics/Shader.hpp>

#include <runner/package/Input.hpp>

#include <vector>

namespace foundry::graphics
{
    host::render::ShaderHandle LoadShader(host::render::Renderer& recorder, host::render::ShaderStage stage, const runner::package::Path& file)
    {
        if (!file.IsFile())
            return {};
        const auto size = file.GetSize();
        if (size < 20 || size > 1024 * 1024 || size % 4 != 0)
            return {};
        std::vector<std::uint32_t> module(size / 4);
        runner::package::Input stream(file);
        if (!stream.read(reinterpret_cast<char*>(module.data()), static_cast<std::streamsize>(size)) || module.front() != 0x07230203)
            return {};
        return recorder.CreateShader(stage, module);
    }

}
