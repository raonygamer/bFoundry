#include <foundry/interface/artwork/IconFiltering.hpp>

#include <foundry/interface/artwork/PromptAtlas.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <array>

namespace foundry::interface
{
    /// Icon material sampling and percentage quantization.
    namespace
    {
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

    }

    IconFiltering::IconFiltering(PromptAtlas& promptAtlas, display::CanvasFilters& registry, host::render::ShaderHandle program) :
        atlas(promptAtlas),
        filters(registry),
        shader(program)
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
                filters.Detach(material);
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
            material = filters.Attach({
                .Texture = sourceTexture,
                .Fragment = shader,
                .Size = { PromptAtlas::FilteredSide, PromptAtlas::FilteredSide },
                .Levels = PromptAtlas::FilteredLevels,
                .Texels = std::make_shared<const std::vector<std::uint32_t>>(std::move(texels)),
                .Parameters = { static_cast<float>(aaStrength) * 0.01f, static_cast<float>(sharpness) * 0.01f, 0.f, 0.f },
            });
        });
    }

    void IconFiltering::ApplyParameters()
    {
        if (material != 0)
        {
            filters.SetParameters(material, { static_cast<float>(aaStrength) * 0.01f, static_cast<float>(sharpness) * 0.01f, 0.0f, 0.0f });
        }
    }
}
