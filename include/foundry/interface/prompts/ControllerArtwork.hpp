#pragma once

#include <foundry/Export.hpp>
#include <foundry/input/controls/Chord.hpp>

#include <foundry/host/Input.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::input
{
    class Bindings;
    class ControllerPorts;
}

namespace foundry::interface
{
    /// A controller's button as prompts show it: its name, and its glyph's in the menus' font.
    struct ButtonPrompt
    {
        std::string_view Label; ///< Text to show when artwork is unavailable.
        std::string_view Icon;  ///< Atlas key for the button's graphic.
    };

    /// The names and glyphs of the buttons of the controller the player uses, as its family labels them.
    /// Thread-safe.
    class FOUNDRY_API ControllerArtwork
    {
    public:
        /// Binds prompt resolution to the active controller and mappings.
        ///
        /// @param connectedPorts Port table borrowed for this object's lifetime.
        /// @param activeBindings Bindings borrowed for this object's lifetime.
        ControllerArtwork(const input::ControllerPorts& connectedPorts, const input::Bindings& activeBindings) noexcept :
            ports(connectedPorts),
            bindings(activeBindings)
        {
        }

        /// Looks up a physical button, using Xbox labels for unspecified buttons.
        ///
        /// @param family Host controller family.
        /// @param button Button in console order.
        /// @return The label and icon key in static storage, both empty for indices outside 0 to 15.
        static ButtonPrompt Resolve(foundry::host::ControllerFamily family, std::int32_t button) noexcept;

        /// Queries the active controller through the port table.
        ///
        /// @return Family of the controller in use, falling back to the first port.
        foundry::host::ControllerFamily GetFamily() const noexcept;

        /// Resolves a button for the current controller.
        ///
        /// @param button Button in console order.
        /// @return Static label and artwork name, empty for an invalid button.
        ButtonPrompt Physical(std::int32_t button) const noexcept;

        /// @param family Controller used to name each physical member.
        /// @param mask Complete binding, including extra controls and touchpad gestures.
        /// @return Printable button names separated by plus signs.
        static std::string Combination(foundry::host::ControllerFamily family, input::ButtonMask mask);

        /// Maps an action through the active bindings before resolving its prompt.
        ///
        /// @param action Gamepad layout action index.
        /// @return Current controller label and icon key, empty for an invalid mapping.
        ButtonPrompt Action(std::int32_t action) const;

        /// Chooses the keyboard or controller artwork for a menu footer.
        ///
        /// @param button Button in console order.
        /// @param key Keyboard atlas name.
        /// @param keyboard True while the keyboard supplies prompts.
        /// @return The borrowed key for keyboard input or a static button icon, using a combined vertical arrow
        ///         for pad up.
        std::string_view Legend(std::int32_t button, std::string_view key, bool keyboard) const noexcept;

    private:
        const input::ControllerPorts& ports; ///< Borrowed source of the active controller family.
        const input::Bindings& bindings;     ///< Borrowed action-to-button mapping.
    };
}
