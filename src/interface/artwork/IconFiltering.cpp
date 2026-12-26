#include <foundry/interface/artwork/IconFiltering.hpp>

#include <foundry/interface/artwork/PromptAtlas.hpp>

#include <foundry/Logger.hpp>

#include <foundry/host/Presentation.hpp>
#include <foundry/host/shader/spirv/ShaderWriter.hpp>

#include <algorithm>
#include <array>

namespace foundry::interface
{
    /// Icon material sampling and percentage quantization.
    namespace
    {
        using foundry::host::shader::ScalarKind;
        using foundry::host::shader::ShaderValue;
        using foundry::host::shader::ShaderWriter;

        /// Taps along each axis of the footprint.
        constexpr std::uint32_t Taps = 2;

        /// Bounds a setting and snaps it to the nearest filter increment.
        ///
        /// @param percent Requested value.
        /// @param most Nonnegative upper limit divisible by PercentStep.
        /// @return The quantized percentage.
        std::int32_t Stepped(std::int32_t percent, std::int32_t most)
        {
            const std::int32_t bounded = std::clamp(percent, 0, most);
            return (bounded + IconFiltering::PercentStep / 2) / IconFiltering::PercentStep * IconFiltering::PercentStep;
        }

        /// Emits the icon sampling shader, choosing a level from tap spacing and sharpening the mean alpha.
        ///
        /// The icons' material: Taps by Taps taps spread over the pixel's footprint, its edges the coordinates'
        /// derivatives times the AA strength (x + 1), each at the level whose texels are as far apart as the
        /// taps; then the alpha steepened toward a smooth step by y.
        ///
        /// @param w Writer for the current material.
        /// @param sampler Sampled 2D texture with the atlas levels.
        /// @param coordinates Normalized atlas UV at the pixel centre.
        /// @param parameters Footprint multiplier minus one in X and edge sharpening fraction in Y.
        /// @return The filtered RGBA value for this pixel.
        ShaderValue WriteIconFootprint(ShaderWriter& w, ShaderWriter::ID sampler, ShaderValue coordinates, ShaderValue parameters)
        {
            const ShaderValue uv = coordinates;
            const ShaderValue strength = w.Maximum(w.Add(w.Component(parameters, 0), w.Constant(1.0f)), w.Constant(0.0f));
            const ShaderValue sharpness = w.Clamp(w.Component(parameters, 1), 0.0f, 1.0f);
            // Taken here, where every pixel of the quad runs the same code.
            const ShaderValue dx = w.Multiply(w.DerivativeX(uv), strength);
            const ShaderValue dy = w.Multiply(w.DerivativeY(uv), strength);
            const ShaderValue size = w.ConvertToFloat(w.Bitcast(w.QuerySize(sampler), ScalarKind::UInt));
            const ShaderValue texelsX = w.Multiply(dx, size);
            const ShaderValue texelsY = w.Multiply(dy, size);
            const ShaderValue spacing = w.Divide(w.SquareRoot(w.Maximum(w.Dot(texelsX, texelsX), w.Dot(texelsY, texelsY))), w.Constant(static_cast<float>(Taps)));
            const ShaderValue level = w.Maximum(w.Extended(GLSLstd450Log2, w.Maximum(spacing, w.Constant(1e-6f))), w.Constant(0.0f));
            ShaderValue sum = w.Constant({ 0.0f, 0.0f, 0.0f, 0.0f });
            for (std::uint32_t j = 0; j < Taps; ++j)
            {
                for (std::uint32_t i = 0; i < Taps; ++i)
                {
                    const float a = (static_cast<float>(i) + 0.5f) / Taps - 0.5f;
                    const float b = (static_cast<float>(j) + 0.5f) / Taps - 0.5f;
                    const ShaderValue tap = w.Add(uv, w.Add(w.Multiply(dx, w.Constant(a)), w.Multiply(dy, w.Constant(b))));
                    sum = w.Add(sum, w.SampleLevel(sampler, spv::Dim::Dim2D, tap, level));
                }
            }
            const ShaderValue mean = w.Multiply(sum, w.Constant(1.0f / (Taps * Taps)));
            const ShaderValue alpha = w.Component(mean, 3);
            const ShaderValue steep = w.SmoothStep(w.Constant(0.125f), w.Constant(0.875f), alpha);
            const ShaderValue shaped = w.Mix(alpha, steep, sharpness);
            return w.Compose({ w.Component(mean, 0), w.Component(mean, 1), w.Component(mean, 2), shaped });
        }
    }

    IconFiltering::IconFiltering(PromptAtlas& promptAtlas, foundry::host::Presentation& display) :
        atlas(promptAtlas),
        presentation(display)
    {
        atlas.WhenMade([this](std::uint32_t data)
        {
            const std::lock_guard lock(mutex);
            texture = data;
            Update();
        });
    }

    IconFiltering::~IconFiltering()
    {
        atlas.WhenMade(nullptr);
        std::future<void> outstanding;
        {
            const std::lock_guard lock(mutex);
            enabled = false;
            outstanding = std::move(work);
        }
        if (outstanding.valid())
        {
            outstanding.wait();
        }
        const std::lock_guard lock(mutex);
        Update();
    }

    void IconFiltering::SetEnabled(bool on)
    {
        const std::lock_guard lock(mutex);
        enabled = on;
        Update();
    }

    void IconFiltering::SetAAStrength(std::int32_t percent)
    {
        const std::lock_guard lock(mutex);
        aaStrength = Stepped(percent, MostAAStrength);
        ApplyParameters();
    }

    void IconFiltering::SetSharpness(std::int32_t percent)
    {
        const std::lock_guard lock(mutex);
        sharpness = Stepped(percent, MostSharpness);
        ApplyParameters();
    }

    void IconFiltering::Update()
    {
        if (!enabled)
        {
            if (material != 0)
            {
                presentation.DetachTextureMaterial(material);
                material = 0;
            }
            return;
        }
        if (texture == 0 || material != 0 || building)
        {
            return;
        }
        building = true;
        work = std::async(std::launch::async, [this, sourceTexture = texture]
        {
            std::vector<std::uint32_t> texels = atlas.GetFilteredLevels();
            const std::lock_guard lock(mutex);
            building = false;
            if (texels.empty())
            {
                Logger::Warn("interface: icon levels not built");
                return;
            }
            if (!enabled || material != 0)
            {
                return;
            }
            material = presentation.AttachTextureMaterial({
                .Texture = sourceTexture,
                .Writer = &WriteIconFootprint,
                .Size = { PromptAtlas::FilteredSide, PromptAtlas::FilteredSide },
                .Levels = PromptAtlas::FilteredLevels,
                .Texels = std::move(texels),
            });
            ApplyParameters();
        });
    }

    void IconFiltering::ApplyParameters()
    {
        if (material != 0)
        {
            presentation.SetTextureMaterialParameters(material, { static_cast<float>(aaStrength) * 0.01f - 1.0f, static_cast<float>(sharpness) * 0.01f, 0.0f, 0.0f });
        }
    }
}
