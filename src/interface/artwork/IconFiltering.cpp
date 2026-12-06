#include <blackout/interface/artwork/IconFiltering.hpp>

#include <blackout/interface/artwork/PromptAtlas.hpp>

#include <blackout/Logger.hpp>

#include <brunner/Presentation.hpp>
#include <brunner/shader/spirv/ShaderWriter.hpp>

#include <algorithm>
#include <array>

namespace blackout::interface
{
    namespace
    {
        using brunner::shader::ScalarKind;
        using brunner::shader::ShaderValue;
        using brunner::shader::ShaderWriter;

        // Taps along each axis of the footprint.
        constexpr std::uint32_t Taps = 2;

        std::int32_t stepped(std::int32_t percent, std::int32_t most)
        {
            const std::int32_t bounded = std::clamp(percent, 0, most);
            return (bounded + IconFiltering::PercentStep / 2) / IconFiltering::PercentStep * IconFiltering::PercentStep;
        }

        // The icons' material: Taps by Taps taps spread over the pixel's footprint, its edges
        // the coordinates' derivatives times the AA strength (x + 1), each at the level whose
        // texels are as far apart as the taps; then the alpha steepened toward a smooth step
        // by y.
        ShaderValue writeIconFootprint(ShaderWriter& w, ShaderWriter::ID sampler, ShaderValue coordinates, ShaderValue parameters)
        {
            const ShaderValue uv = coordinates;
            const ShaderValue strength = w.maximum(w.add(w.component(parameters, 0), w.constant(1.0f)), w.constant(0.0f));
            const ShaderValue sharpness = w.clamp(w.component(parameters, 1), 0.0f, 1.0f);
            // Taken here, where every pixel of the quad runs the same code.
            const ShaderValue dx = w.multiply(w.derivativeX(uv), strength);
            const ShaderValue dy = w.multiply(w.derivativeY(uv), strength);
            const ShaderValue size = w.convertToFloat(w.bitcast(w.size(sampler), ScalarKind::UInt));
            const ShaderValue texelsX = w.multiply(dx, size);
            const ShaderValue texelsY = w.multiply(dy, size);
            const ShaderValue spacing = w.divide(w.squareRoot(w.maximum(w.dot(texelsX, texelsX), w.dot(texelsY, texelsY))), w.constant(static_cast<float>(Taps)));
            const ShaderValue level = w.maximum(w.extended(GLSLstd450Log2, w.maximum(spacing, w.constant(1e-6f))), w.constant(0.0f));
            ShaderValue sum = w.constant({ 0.0f, 0.0f, 0.0f, 0.0f });
            for (std::uint32_t j = 0; j < Taps; ++j)
            {
                for (std::uint32_t i = 0; i < Taps; ++i)
                {
                    const float a = (static_cast<float>(i) + 0.5f) / Taps - 0.5f;
                    const float b = (static_cast<float>(j) + 0.5f) / Taps - 0.5f;
                    const ShaderValue tap = w.add(uv, w.add(w.multiply(dx, w.constant(a)), w.multiply(dy, w.constant(b))));
                    sum = w.add(sum, w.sampleLevel(sampler, spv::Dim::Dim2D, tap, level));
                }
            }
            const ShaderValue mean = w.multiply(sum, w.constant(1.0f / (Taps * Taps)));
            const ShaderValue alpha = w.component(mean, 3);
            const ShaderValue steep = w.smoothStep(w.constant(0.125f), w.constant(0.875f), alpha);
            const ShaderValue shaped = w.mix(alpha, steep, sharpness);
            return w.compose({ w.component(mean, 0), w.component(mean, 1), w.component(mean, 2), shaped });
        }
    }

    IconFiltering::IconFiltering(PromptAtlas& atlas, brunner::Presentation& presentation) :
        m_Atlas(atlas),
        m_Presentation(presentation)
    {
        m_Atlas.whenMade([this](std::uint32_t data)
        {
            const std::lock_guard lock(m_Mutex);
            m_Texture = data;
            update();
        });
    }

    IconFiltering::~IconFiltering()
    {
        m_Atlas.whenMade(nullptr);
        std::future<void> work;
        {
            const std::lock_guard lock(m_Mutex);
            m_Enabled = false;
            work = std::move(m_Work);
        }
        if (work.valid())
        {
            work.wait();
        }
        const std::lock_guard lock(m_Mutex);
        update();
    }

    void IconFiltering::setEnabled(bool enabled)
    {
        const std::lock_guard lock(m_Mutex);
        m_Enabled = enabled;
        update();
    }

    void IconFiltering::setAAStrength(std::int32_t percent)
    {
        const std::lock_guard lock(m_Mutex);
        m_AAStrength = stepped(percent, MostAAStrength);
        applyParameters();
    }

    void IconFiltering::setSharpness(std::int32_t percent)
    {
        const std::lock_guard lock(m_Mutex);
        m_Sharpness = stepped(percent, MostSharpness);
        applyParameters();
    }

    void IconFiltering::update()
    {
        if (!m_Enabled)
        {
            if (m_Material != 0)
            {
                m_Presentation.detachTextureMaterial(m_Material);
                m_Material = 0;
            }
            return;
        }
        if (m_Texture == 0 || m_Material != 0 || m_Building)
        {
            return;
        }
        m_Building = true;
        m_Work = std::async(std::launch::async, [this, texture = m_Texture]
        {
            std::vector<std::uint32_t> texels = m_Atlas.filteredLevels();
            const std::lock_guard lock(m_Mutex);
            m_Building = false;
            if (texels.empty())
            {
                Logger::warn("interface: icon levels not built");
                return;
            }
            if (!m_Enabled || m_Material != 0)
            {
                return;
            }
            m_Material = m_Presentation.attachTextureMaterial({
                .Texture = texture,
                .Writer = &writeIconFootprint,
                .Size = { PromptAtlas::FilteredSide, PromptAtlas::FilteredSide },
                .Levels = PromptAtlas::FilteredLevels,
                .Texels = std::move(texels),
            });
            applyParameters();
        });
    }

    void IconFiltering::applyParameters()
    {
        if (m_Material != 0)
        {
            m_Presentation.setTextureMaterialParameters(m_Material, { static_cast<float>(m_AAStrength) * 0.01f - 1.0f, static_cast<float>(m_Sharpness) * 0.01f, 0.0f, 0.0f });
        }
    }
}
