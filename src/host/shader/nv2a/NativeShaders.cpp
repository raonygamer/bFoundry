#include <foundry/host/shader/nv2a/NativeShaders.hpp>

#include <foundry/host/shader/nv2a/DisplayRamp.hpp>
#include <foundry/host/shader/nv2a/ShaderInterface.hpp>
#include <foundry/host/shader/spirv/ShaderWriter.hpp>

#include <array>

namespace foundry::host::shader::nv2a
{
    std::vector<std::uint32_t> WriteNativeVertexShader()
    {
        ShaderWriter w(spv::ExecutionModel::Vertex);
        constexpr std::array<std::uint32_t, 1> Rows = { 1 };
        const ShaderWriter::ID transform = w.UniformBlock(UniformSet, VertexConstantsBinding, Rows, "NativeTransform");
        const ShaderValue mapping = w.Member(transform, 0, 0);
        const ShaderValue position = w.Load(w.Input(ScalarKind::Float, 2, 0), ScalarKind::Float, 2);
        const ShaderValue coordinates = w.Load(w.Input(ScalarKind::Float, 2, 1), ScalarKind::Float, 2);
        const ShaderValue colour = w.Load(w.Input(ScalarKind::Float, 4, 2), ScalarKind::Float, 4);
        const ShaderValue depth = w.Load(w.Input(ScalarKind::Float, 1, 3), ScalarKind::Float, 1);
        // Target pixels' y grows downward, as the surface's does.
        const ShaderValue clip = w.Add(w.Multiply(position, w.Swizzle(mapping, { 0, 1 })), w.Swizzle(mapping, { 2, 3 }));
        w.Store(w.BuiltInOutput(spv::BuiltIn::Position, ScalarKind::Float, 4), w.Compose({ clip, depth, w.Constant(1.f) }));
        w.Store(w.Output(ScalarKind::Float, 2, 0), coordinates);
        w.Store(w.Output(ScalarKind::Float, 4, 1), colour);
        return w.Finish();
    }

    namespace
    {
        /// Builds one of the native image pipelines without a branch in the resulting shader.
        ///
        /// @param display Whether to compensate for the pending display transfer.
        /// @return Fragment module in SPIR-V words.
        std::vector<std::uint32_t> NativeFragment(bool display)
        {
            ShaderWriter w(spv::ExecutionModel::Fragment);
            const ShaderWriter::ID image = w.Sampler(TextureSet, NativeImageBinding, spv::Dim::Dim2D);
            const ShaderValue coordinates = w.Load(w.Input(ScalarKind::Float, 2, 0), ScalarKind::Float, 2);
            const ShaderValue colour = w.Load(w.Input(ScalarKind::Float, 4, 1), ScalarKind::Float, 4);
            ShaderValue pixel = w.Multiply(w.Sample(image, spv::Dim::Dim2D, coordinates), colour);
            if (display)
            {
                const ShaderWriter::ID inverse = w.Sampler(TextureSet, DisplayRampBinding, spv::Dim::Dim2D);
                pixel = SampleDisplayRamp(w, inverse, pixel);
            }
            w.Store(w.Output(ScalarKind::Float, 4, 0), pixel);
            return w.Finish();
        }
    }

    std::vector<std::uint32_t> WriteNativeFragmentShader()
    {
        return NativeFragment(false);
    }

    std::vector<std::uint32_t> WriteDisplayImageFragmentShader()
    {
        return NativeFragment(true);
    }
}
