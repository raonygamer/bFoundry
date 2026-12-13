#pragma once

#include <foundry/input/settings/InputValue.hpp>
#include <foundry/settings/Settings.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <span>
#include <string>
#include <string_view>

namespace foundry::input
{
    // A group of input settings, kept in the settings' section featureName: read as made, read
    // on any thread, and changed by the options menu, which saves them.
    template <class Control, std::size_t Count>
    class InputPreferences
    {
    public:
        InputPreferences(Settings& store, std::string_view featureName, const std::array<InputValue, Count>& definitions) :
            settings(store),
            feature(featureName),
            fields(definitions)
        {
            const auto horizontal = static_cast<std::size_t>(Control::Horizontal);
            const auto vertical = static_cast<std::size_t>(Control::Vertical);
            for (std::size_t i = 0; i < Count; i++)
            {
                // Where there is no vertical setting, the view tilts as fast as it turns.
                const double fallback = i == vertical ? Value(static_cast<Control>(horizontal)) : fields[i].Default;
                const double read = fields[i].Validate(settings.Real(feature, fields[i].Name, fallback));
                values[i].store(read, std::memory_order_relaxed);
                settings.SetReal(feature, fields[i].Name, read);
            }
        }

        double Value(Control control) const noexcept
        {
            return values[static_cast<std::size_t>(control)].load(std::memory_order_relaxed);
        }

        bool On(Control control) const noexcept
        {
            return Value(control) != 0.;
        }

        // Scales the view's turn by the sensitivities, aimed or not.
        void Look(float& x, float& y, bool aiming) const noexcept
        {
            x *= static_cast<float>(Value(aiming ? Control::AimHorizontal : Control::Horizontal));
            y *= static_cast<float>(Value(aiming ? Control::AimVertical : Control::Vertical));
        }

        // Steps the setting step times, saving it where it changed, and returns it as the menu
        // shows it.
        std::string Step(Control control, std::int32_t step)
        {
            const auto i = static_cast<std::size_t>(control);
            std::scoped_lock lock(mutex);
            double current = values[i].load(std::memory_order_relaxed);
            std::string text = fields[i].Describe(current, step);
            if (step != 0)
            {
                values[i].store(current, std::memory_order_relaxed);
                settings.SetReal(feature, fields[i].Name, current);
            }
            return text;
        }

        void Reset()
        {
            std::scoped_lock lock(mutex);
            for (std::size_t i = 0; i < Count; i++)
            {
                values[i].store(fields[i].Default, std::memory_order_relaxed);
                settings.SetReal(feature, fields[i].Name, fields[i].Default);
            }
        }

    private:
        Settings& settings;
        std::string feature;
        const std::array<InputValue, Count>& fields;
        std::array<std::atomic<double>, Count> values = {};
        std::mutex mutex;
    };
}
