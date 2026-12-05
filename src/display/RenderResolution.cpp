#include <blackout/display/RenderResolution.hpp>

#include <brunner/Presentation.hpp>

#include <algorithm>
#include <format>

namespace blackout::display
{
    void RenderResolution::setPercent(std::int32_t percent) noexcept
    {
        m_Percent = std::clamp(percent, LeastPercent, MostPercent);
        m_Presentation.setRenderResolution(static_cast<std::uint32_t>(m_Percent));
    }

    void RenderResolution::step(int steps) noexcept
    {
        constexpr std::int32_t count = (MostPercent - LeastPercent) / Step + 1;
        const std::int32_t index = (m_Percent - LeastPercent) / Step;
        setPercent(LeastPercent + Step * (((index + steps) % count + count) % count));
    }

    std::string RenderResolution::label() const
    {
        const auto [width, height] = m_Presentation.outputSize();
        if (width == 0 || height == 0)
        {
            return std::format("{}%", m_Percent);
        }
        const std::uint64_t percent = static_cast<std::uint64_t>(m_Percent);
        return std::format("{}% ({}x{})", m_Percent, width * percent / 100, height * percent / 100);
    }
}
