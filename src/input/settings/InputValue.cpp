#include "InputValue.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace input
{
    namespace
    {
        int stepRange(int value, int first, int last, int increment, int step)
        {
            const int count = (last - first) / increment + 1, index = (std::clamp(value, first, last) - first) / increment;
            return first + increment * ((index + step % count + count) % count);
        }
    }

    void InputValue::validate(blackout::Preference& entry) const
    {
        if (entry.Type == blackout::PreferenceType::Floating && !std::isfinite(float(entry.asFloat())))
            entry = Default;
        if (Display == Format::DeadZone)
            entry = blackout::Preference::floating(entry.Key, std::clamp(entry.asFloat(), 0., 1.));
        if (Display == Format::Percent && (entry.Value < 0 || entry.Value > Maximum))
            entry = Default;
    }

    void InputValue::describe(blackout::Preference& entry, int step, char* text, std::size_t size) const
    {
        switch (Display)
        {
        case Format::Sensitivity: {
            int shown = int(std::lround(std::clamp(float(entry.asFloat()) * 50.f, 1.f, 200.f)));
            if (step)
            {
                shown = stepRange(shown, 1, 200, 1, step);
                entry = blackout::Preference::floating(entry.Key, float(shown) / 50.f);
            }
            std::snprintf(text, size, "%.1f", float(shown) / 10.f);
            break;
        }
        case Format::DeadZone: {
            const auto zone = float(entry.asFloat());
            if (step)
                entry = blackout::Preference::floating(entry.Key, float(stepRange(int(std::lround((zone > 0 ? zone : RetailDeadZone) * 100.f)), 1, 100, 1, step)) / 100.f);
            if (entry.asFloat() == 0)
                std::snprintf(text, size, "%.2f (DEFAULT)", RetailDeadZone);
            else
                std::snprintf(text, size, "%.2f", entry.asFloat());
            break;
        }
        case Format::Toggle:
            if (step)
                entry.Value = !entry.Value;
            std::snprintf(text, size, "%s", entry.Value ? "ON" : "OFF");
            break;
        case Format::Percent:
            if (step)
                entry.Value = stepRange(int(entry.Value), Minimum, Maximum, Increment, step);
            std::snprintf(text, size, "%d%%", int(entry.Value));
            break;
        }
    }
}
