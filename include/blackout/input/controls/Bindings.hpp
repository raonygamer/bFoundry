#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/controls/GamepadLayout.hpp>

#include <functional>
#include <mutex>

namespace blackout
{
    class Settings;
}

namespace blackout::input
{
    // The controller's button bindings, in the settings' "controller" section as
    // "controller_layout": the game's actions moved between buttons. Read on any thread;
    // changed by the options menu.
    class BLACKOUT_API Bindings
    {
    public:
        // pressed gives the button held on the controller in use, by GamepadLayout's
        // order, or -1; cancelled whether a capture is cancelled.
        Bindings(Settings& settings, std::function<std::int32_t()> pressed, std::function<bool()> cancelled);

        GamepadLayout layout() const;

        // Moves the buttons the title reads to the actions bound to them.
        static void remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept;

        // Captures the button for action: swaps the action's button with that of the action
        // the pressed one was bound to.
        void capture(GamepadCapture& state, std::int32_t action);

        void reset();

    private:
        Settings& m_Settings;
        std::function<std::int32_t()> m_Pressed;
        std::function<bool()> m_Cancelled;
        mutable std::mutex m_Mutex;
        GamepadLayout m_Layout;
    };
}
