#include <foundry/ui/options/GameRows.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/ui/PageScripts.hpp>

#include <cmath>
#include <string>
#include <variant>

namespace foundry::ui::options
{
    namespace
    {
        constexpr std::int32_t LeastVolume = 0;
        constexpr std::int32_t MostVolume = 100;
        constexpr std::int32_t VolumeStep = 10;

        // The variable as a whole number, 0 where it is not there.
        std::int32_t number(std::string_view variable)
        {
            const std::optional<PageScripts::Value> value = runtime().pageScripts().variable(variable);
            if (!value)
            {
                return 0;
            }
            if (const auto* const whole = std::get_if<std::int32_t>(&*value))
            {
                return *whole;
            }
            if (const auto* const real = std::get_if<float>(&*value))
            {
                return static_cast<std::int32_t>(std::lround(*real));
            }
            return 0;
        }

        void set(std::string_view native, std::int32_t value)
        {
            const std::string parameter = std::to_string(value);
            runtime().pageScripts().call(native, { parameter });
        }

        std::function<bool()> registered(std::string native)
        {
            return [native = std::move(native)]
            {
                return runtime().pageScripts().registered(native);
            };
        }
    }

    OptionRow gameToggle(std::string label, std::string variable, std::string native)
    {
        OptionRow row = OptionRow::toggle(std::move(label), [variable]
        {
            return number(variable) == 1;
        }, [native](bool on)
        {
            set(native, on ? 1 : 0);
        });
        row.setAvailable(registered(std::move(native)));
        return row;
    }

    OptionRow gameVolume(std::string label, std::string variable, std::string native)
    {
        OptionRow row = OptionRow::range(std::move(label), LeastVolume, MostVolume, VolumeStep, {}, [variable]
        {
            return number(variable);
        }, [native](std::int32_t volume)
        {
            set(native, volume);
        });
        row.setAvailable(registered(std::move(native)));
        return row;
    }
}
