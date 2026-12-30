#pragma once

#include <foundry/host/shader/nv2a/DisplayShaders.hpp>
#include <foundry/host/shader/spirv/ShaderWriter.hpp>

/// @file
/// Shared sampling coordinates for the title's display transfer and its inverse.
namespace foundry::host::shader::nv2a
{
    /// Samples the three channel curves independently at texel centers.
    ///
    /// @param w Fragment shader being built.
    /// @param ramp Sampler for a one-row color table with DisplayRampEntries columns.
    /// @param color Normalized RGBA to transform.
    /// @return Mapped RGB with the original alpha.
    inline ShaderValue SampleDisplayRamp(ShaderWriter& w, ShaderWriter::ID ramp, ShaderValue color)
    {
        // Entry i of the ramp is the centre of texel i.
        constexpr float Entries = static_cast<float>(DisplayRampEntries);
        const ShaderValue entry = w.Add(w.Multiply(w.Swizzle(color, { 0, 1, 2 }), w.Constant((Entries - 1.0f) / Entries)), w.Constant(0.5f / Entries));
        const ShaderValue row = w.Constant(0.5f);
        ShaderValue channels[3];
        for (std::uint32_t channel = 0; channel < 3; channel++)
        {
            const ShaderValue looked = w.Sample(ramp, spv::Dim::Dim2D, w.Compose({ w.Component(entry, channel), row }));
            channels[channel] = w.Component(looked, channel);
        }
        return w.Compose({ channels[0], channels[1], channels[2], w.Component(color, 3) });
    }
}
