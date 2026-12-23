#include <foundry/input/controls/Bindings.hpp>

#include <foundry/settings/Settings.hpp>

#include <string>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "controller";    ///< Settings section for the physical controller.
        constexpr std::string_view Key = "controller_layout"; ///< Property storing the button permutation.
    }

    Bindings::Bindings(Settings& store, std::function<std::int32_t()> pressedButton, std::function<bool()> captureCancelled) :
        settings(store),
        pressed(std::move(pressedButton)),
        cancelled(std::move(captureCancelled))
    {
        const std::string saved = settings.Text(Section, Key, GamepadLayout::Buttons);
        if (saved.size() == GamepadLayout::Count && std::ranges::is_permutation(saved, GamepadLayout::Buttons))
        {
            std::ranges::copy(saved, layout.Keys.begin());
        }
        else
        {
            Reset();
        }
    }

    GamepadLayout Bindings::GetLayout() const
    {
        std::scoped_lock lock(mutex);
        return layout;
    }

    void Bindings::Remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept
    {
        if (layout.IsOriginal())
        {
            return;
        }
        std::array<std::uint8_t, 8> outputs = {};
        std::uint16_t digital = 0;
        for (std::int32_t i = 0; i < static_cast<std::int32_t>(GamepadLayout::Count); i++)
        {
            const std::int32_t source = layout.Physical(i);
            const std::uint8_t pressure = source < 8 ? analog[source] : static_cast<std::uint8_t>((buttons >> (source - 8) & 1) * 255);
            if (i < 8)
            {
                outputs[i] = pressure;
            }
            else if (pressure >= 32)
            {
                digital |= static_cast<std::uint16_t>(1u << (i - 8));
            }
        }
        analog = outputs;
        buttons = digital;
    }

    std::int32_t Bindings::TakeButton(GamepadCapture& state)
    {
        if (state.Done)
        {
            return -1;
        }
        const std::int32_t button = pressed();
        if (cancelled())
        {
            state.Finishing = true;
        }
        if (button < 0)
        {
            state.Armed = true;
            state.Done = state.Finishing;
            return -1;
        }
        if (!state.Armed || state.Finishing)
        {
            return -1;
        }
        state.Finishing = true;
        return button;
    }

    void Bindings::Capture(GamepadCapture& state, std::int32_t action)
    {
        if (action < 0 || static_cast<std::size_t>(action) >= GamepadLayout::Count)
        {
            state.Done = true;
        }
        const std::int32_t button = TakeButton(state);
        if (button < 0)
        {
            return;
        }
        {
            std::scoped_lock lock(mutex);
            const std::int32_t other = layout.Action(button);
            if (other == action || other < 0)
            {
                return;
            }
            std::swap(layout.Keys[action], layout.Keys[other]);
            settings.SetText(Section, Key, layout.GetText());
        }
        settings.Save();
    }

    void Bindings::Reset()
    {
        std::scoped_lock lock(mutex);
        layout = {};
        settings.SetText(Section, Key, layout.GetText());
    }
}
