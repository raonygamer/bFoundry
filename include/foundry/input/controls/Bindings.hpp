#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/GamepadLayout.hpp>

#include <functional>
#include <mutex>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    // The controller's button bindings, in the settings' "controller" section as
    // "controller_layout": the game's actions moved between buttons. Read on any thread;
    // changed by the options menu.
    class FOUNDRY_API Bindings
    {
    public:
        // pressedButton gives the button held on the controller in use, by GamepadLayout's
        // order, or -1; captureCancelled whether a capture is cancelled.
        Bindings(Settings& store, std::function<std::int32_t()> pressedButton, std::function<bool()> captureCancelled);

        GamepadLayout GetLayout() const;

        // Moves the buttons the title reads to the actions bound to them.
        static void Remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept;

        // Captures the button for action: swaps the action's button with that of the action
        // the pressed one was bound to.
        void Capture(GamepadCapture& state, std::int32_t action);

        void Reset();

    private:
        Settings& settings;
        std::function<std::int32_t()> pressed;
        std::function<bool()> cancelled;
        mutable std::mutex mutex;
        GamepadLayout layout;
    };
}
