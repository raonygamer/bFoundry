#pragma once

#include <brunner/Input.hpp>

#include <cstdint>
#include <string_view>

namespace blackout::input
{
    class ActiveDevice;
    class Bindings;
}

namespace blackout::interface
{
    // A controller's button as prompts show it: its name, and its glyph's in the menus' font.
    struct ButtonPrompt
    {
        std::string_view Label;
        std::string_view Icon;
    };

    // The names and glyphs of the buttons of the controller the player uses, as its family
    // labels them. Thread-safe.
    class ControllerArtwork
    {
    public:
        ControllerArtwork(const brunner::Input& input, const input::ActiveDevice& device, const input::Bindings& bindings) noexcept :
            m_Input(input),
            m_Device(device),
            m_Bindings(bindings)
        {
        }

        // The button, by the console's controller's order, as family labels it.
        static ButtonPrompt resolve(brunner::ControllerFamily family, std::int32_t button) noexcept;

        // The family of the host's controller used last, or of the first on a port.
        brunner::ControllerFamily family() const noexcept;

        // The button, as the controller used labels it.
        ButtonPrompt physical(std::int32_t button) const noexcept;

        // The button an action of the game's reads, as bound, as the controller used labels it.
        ButtonPrompt action(std::int32_t action) const;

        // A footer's glyph for the button, or key while the keyboard is used.
        std::string_view legend(std::int32_t button, std::string_view key, bool keyboard) const noexcept;

    private:
        const brunner::Input& m_Input;
        const input::ActiveDevice& m_Device;
        const input::Bindings& m_Bindings;
    };
}
