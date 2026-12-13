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
    /// Validated preferences from one input settings section.
    ///
    /// @tparam Control Contiguous option indices including normal and aimed sensitivities.
    /// @tparam Count Number of definitions and stored values.
    /// @note Read from any thread after construction. The options menu serializes edits to the shared settings
    ///       document.
    template <class Control, std::size_t Count>
    class InputPreferences
    {
    public:
        /// Loads the section, defaulting an absent vertical sensitivity to the horizontal value.
        ///
        /// @param store Settings retained for edits.
        /// @param featureName Section key copied into the group.
        /// @param definitions Field definitions in control order, borrowed for the group's lifetime.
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

        /// Reads a single setting independently of other fields.
        ///
        /// @param control Setting to display or change.
        /// @return The last published numeric value.
        double Value(Control control) const noexcept
        {
            return values[static_cast<std::size_t>(control)].load(std::memory_order_relaxed);
        }

        /// Interprets the selected value as a switch.
        ///
        /// @param control Setting to display or change.
        /// @return True for any nonzero value.
        bool On(Control control) const noexcept
        {
            return Value(control) != 0.;
        }

        /// Applies independent horizontal and vertical sensitivity multipliers.
        ///
        /// @param x Horizontal turn scaled in place.
        /// @param y Vertical turn scaled in place.
        /// @param aiming Whether to use the aimed sensitivities.
        void Look(float& x, float& y, bool aiming) const noexcept
        {
            x *= static_cast<float>(Value(aiming ? Control::AimHorizontal : Control::Horizontal));
            y *= static_cast<float>(Value(aiming ? Control::AimVertical : Control::Vertical));
        }

        /// Formats the selected control and records nonzero steps in the settings document.
        ///
        /// @param control Setting to display or change.
        /// @param step Signed number of positions to move, zero to read without stepping.
        /// @return Menu label after the requested step.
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

        /// Restores all declared defaults and queues them for the next save.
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
        Settings& settings;                                 ///< Runtime document receiving edits.
        std::string feature;                                ///< Section key within the document.
        const std::array<InputValue, Count>& fields;        ///< Borrowed defaults and stepping rules.
        std::array<std::atomic<double>, Count> values = {}; ///< Per-control snapshots for concurrent polling.
        std::mutex mutex;                                   ///< Serializes edits and resets in this group.
    };
}
