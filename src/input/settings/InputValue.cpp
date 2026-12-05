#include <blackout/input/settings/InputValue.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace blackout::input
{
    namespace
    {
        std::int32_t stepRange(std::int32_t value, std::int32_t first, std::int32_t last, std::int32_t increment, std::int32_t step)
        {
            const std::int32_t count = (last - first) / increment + 1;
            const std::int32_t index = (std::clamp(value, first, last) - first) / increment;
            return first + increment * ((index + step % count + count) % count);
        }
    }

    double InputValue::validate(double value) const noexcept
    {
        if (!std::isfinite(value))
        {
            return Default;
        }
        switch (Display)
        {
        case Format::DeadZone:
            return std::clamp(value, 0., 1.);
        case Format::Percent:
            return value < 0. || value > Maximum ? Default : std::round(value);
        case Format::Toggle:
            return value != 0. ? 1. : 0.;
        default:
            return value;
        }
    }

    std::string InputValue::describe(double& value, std::int32_t step) const
    {
        switch (Display)
        {
        case Format::Sensitivity: {
            std::int32_t shown = static_cast<std::int32_t>(std::lround(std::clamp(value * 50., 1., 200.)));
            if (step != 0)
            {
                shown = stepRange(shown, 1, 200, 1, step);
                value = shown / 50.;
            }
            return std::format("{:.1f}", shown / 10.);
        }
        case Format::DeadZone:
            if (step != 0)
            {
                const auto hundredths = static_cast<std::int32_t>(std::lround((value > 0. ? value : RetailDeadZone) * 100.));
                value = stepRange(hundredths, 1, 100, 1, step) / 100.;
            }
            return value == 0. ? std::format("{:.2f} (DEFAULT)", RetailDeadZone) : std::format("{:.2f}", value);
        case Format::Toggle:
            if (step != 0)
            {
                value = value != 0. ? 0. : 1.;
            }
            return value != 0. ? "ON" : "OFF";
        case Format::Percent:
            if (step != 0)
            {
                value = stepRange(static_cast<std::int32_t>(value), Minimum, Maximum, Increment, step);
            }
            return std::format("{}%", static_cast<std::int32_t>(value));
        }
        return {};
    }
}
