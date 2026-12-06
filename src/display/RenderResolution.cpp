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
        // The height rendered at, short enough to read beside the label in the preview's
        // narrowed window.
        const std::uint32_t height = m_Presentation.outputSize()[1];
        if (height == 0)
        {
            return std::format("{}%", m_Percent);
        }
        return std::format("{}% ({}p)", m_Percent, static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(m_Percent) / 100);
    }
}
