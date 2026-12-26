#include <foundry/display/RenderResolution.hpp>

#include <foundry/host/Presentation.hpp>

#include <algorithm>
#include <format>

namespace foundry::display
{
    void RenderResolution::SetPercent(std::int32_t requested) noexcept
    {
        percent = std::clamp(requested, LeastPercent, MostPercent);
        presentation.SetRenderResolution(static_cast<std::uint32_t>(percent));
    }

    void RenderResolution::Step(int steps) noexcept
    {
        constexpr std::int32_t Count = (MostPercent - LeastPercent) / PercentStep + 1;
        const std::int32_t index = (percent - LeastPercent) / PercentStep;
        SetPercent(LeastPercent + PercentStep * (((index + steps) % Count + Count) % Count));
    }

    std::string RenderResolution::GetLabel() const
    {
        // The height rendered at, short enough to read beside the label in the preview's
        // narrowed window.
        const std::uint32_t height = presentation.GetOutputSize()[1];
        if (height == 0)
        {
            return std::format("{}%", percent);
        }
        return std::format("{}% ({}p)", percent, static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(percent) / 100);
    }
}
