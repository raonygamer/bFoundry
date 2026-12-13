#pragma once

#include <foundry/Export.hpp>

#include <runner/Input.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::input
{
    class Bindings;
    class ControllerPorts;
}

namespace foundry::interface
{
    // A controller's button as prompts show it: its name, and its glyph's in the menus' font.
    struct ButtonPrompt
    {
        std::string_view Label;
        std::string_view Icon;
    };

    // The names and glyphs of the buttons of the controller the player uses, as its family
    // labels them. Thread-safe.
    class FOUNDRY_API ControllerArtwork
    {
    public:
        ControllerArtwork(const input::ControllerPorts& connectedPorts, const input::Bindings& activeBindings) noexcept :
            ports(connectedPorts),
            bindings(activeBindings)
        {
        }

        // The button, by the console's controller's order, as family labels it.
        static ButtonPrompt Resolve(runner::ControllerFamily family, std::int32_t button) noexcept;

        // The family of the host's controller in use, or of the first port's.
        runner::ControllerFamily GetFamily() const noexcept;

        // The button, as the controller used labels it.
        ButtonPrompt Physical(std::int32_t button) const noexcept;

        // The button an action of the game's reads, as bound, as the controller used labels it.
        ButtonPrompt Action(std::int32_t action) const;

        // A footer's glyph for the button, or key while the keyboard is used.
        std::string_view Legend(std::int32_t button, std::string_view key, bool keyboard) const noexcept;

    private:
        const input::ControllerPorts& ports;
        const input::Bindings& bindings;
    };
}
