#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/ui/options/OptionControls.hpp>

#include <array>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class MenuLegends;

    /// The options pages' commands as the player presses them: APPLY on the key the settings name, F unless they
    /// name another, or the button the controller's X action is on; DEFAULTS on R or Y's. Their glyphs are the
    /// legends' (MenuLegends). On the title's thread.
    class FOUNDRY_API OptionPrompts final : public ui::options::OptionControls
    {
    public:
        /// Reads configured command keys, falling back to defaults for unrecognized names.
        ///
        /// @param playerControls Live controls borrowed for polling and mapping.
        /// @param menuLegends Glyph resolver borrowed for drawing.
        /// @param settings Source of the key names at construction.
        OptionPrompts(input::Controls& playerControls, const MenuLegends& menuLegends, Settings& settings);

        /// Tests the configured key and mapped controller action.
        ///
        /// @param command Apply or restore defaults.
        /// @return True while either control is down.
        bool Held(ui::options::OptionCommand command) const override;
        /// Chooses artwork for a configured option command.
        ///
        /// @param command Apply or restore defaults.
        /// @return One-based atlas image, or zero if unavailable.
        std::uint32_t Glyph(ui::options::OptionCommand command) const override;
        /// Tests a specific desktop key or controller button.
        ///
        /// @param key Desktop key name.
        /// @param button Button in console order.
        /// @return True if either is held.
        bool Held(std::string_view key, std::int32_t button) const override;
        /// Resolves explicit prompt choices through the active device.
        ///
        /// @param button Button in console order.
        /// @param key Keyboard artwork key.
        /// @return One-based atlas image, or zero if unavailable.
        std::uint32_t Glyph(std::int32_t button, std::string_view key) const override;

        /// Gets the configured keyboard artwork identifier.
        ///
        /// @param command Apply or restore defaults.
        /// @return Key name for the active layout with the keyboard prefix.
        std::string Key(ui::options::OptionCommand command) const;

        /// Resolves a command through the current controller bindings.
        ///
        /// @param command Apply or restore defaults.
        /// @return Physical button index mapped to the corresponding game action.
        std::int32_t Button(ui::options::OptionCommand command) const;

    private:
        input::Controls& controls;               ///< Borrowed input state for polling and mapping.
        const MenuLegends& legends;              ///< Shared glyph lookup following the active device.
        std::array<input::KeyCode, 2> keys = {}; ///< Resolved desktop key codes in OptionCommand order.
    };
}
