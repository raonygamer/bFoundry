#include <foundry/host/shader/nv2a/DisplayShaders.hpp>

#include <foundry/host/shader/nv2a/DisplayRamp.hpp>
#include <foundry/host/shader/nv2a/ShaderInterface.hpp>
#include <foundry/host/shader/spirv/ShaderWriter.hpp>

namespace foundry::host::shader::nv2a
{
    std::vector<std::uint32_t> WriteDisplayVertexShader()
    {
        ShaderWriter w(spv::ExecutionModel::Vertex);
        // Vertices 0, 1 and 2 at texture coordinates (0, 0), (2, 0) and (0, 2): the
        // triangle's part inside the target covers it once.
        const ShaderValue index = w.Load(w.BuiltInInput(spv::BuiltIn::VertexIndex, ScalarKind::Int, 1), ScalarKind::Int, 1);
        const ShaderValue two = w.ConstantInt(2);
        const ShaderValue u = w.Integer(spv::Op::OpBitwiseAnd, w.Integer(spv::Op::OpShiftLeftLogical, index, w.ConstantInt(1)), two);
        const ShaderValue v = w.Integer(spv::Op::OpBitwiseAnd, index, two);
        const ShaderValue coordinates = w.Compose({ w.ConvertToFloat(u), w.ConvertToFloat(v) });
        w.Store(w.Output(ScalarKind::Float, 2, 0), coordinates);
        // Target pixels' y grows downward, as texture coordinates' v does.
        const ShaderValue position = w.Subtract(w.Multiply(coordinates, w.Constant(2.0f)), w.Constant(1.0f));
        w.Store(w.BuiltInOutput(spv::BuiltIn::Position, ScalarKind::Float, 4), w.Compose({ position, w.Constant({ 0.0f, 1.0f }) }));
        return w.Finish();
    }

    std::vector<std::uint32_t> WriteGammaFragmentShader()
    {
        ShaderWriter w(spv::ExecutionModel::Fragment);
        const ShaderWriter::ID source = w.Sampler(TextureSet, DisplaySourceBinding, spv::Dim::Dim2D);
        const ShaderWriter::ID ramp = w.Sampler(TextureSet, DisplayRampBinding, spv::Dim::Dim2D);
        const ShaderValue coordinates = w.Load(w.Input(ScalarKind::Float, 2, 0), ScalarKind::Float, 2);
        const ShaderValue color = w.Sample(source, spv::Dim::Dim2D, coordinates);
        w.Store(w.Output(ScalarKind::Float, 4, 0), SampleDisplayRamp(w, ramp, color));
        return w.Finish();
    }

    std::vector<std::uint32_t> WriteCopyFragmentShader()
    {
        ShaderWriter w(spv::ExecutionModel::Fragment);
        const ShaderWriter::ID source = w.Sampler(TextureSet, DisplaySourceBinding, spv::Dim::Dim2D);
        const ShaderValue coordinates = w.Load(w.Input(ScalarKind::Float, 2, 0), ScalarKind::Float, 2);
        w.Store(w.Output(ScalarKind::Float, 4, 0), w.Sample(source, spv::Dim::Dim2D, coordinates));
        return w.Finish();
    }
}
