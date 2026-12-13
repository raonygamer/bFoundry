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

    // The options pages' commands as the player presses them: APPLY on the key the settings
    // name, F unless they name another, or the button the controller's X action is on;
    // DEFAULTS on R or Y's. Their glyphs are the legends' (MenuLegends). On the title's
    // thread.
    class FOUNDRY_API OptionPrompts final : public ui::options::OptionControls
    {
    public:
        // playerControls and menuLegends must outlive the prompts.
        OptionPrompts(input::Controls& playerControls, const MenuLegends& menuLegends, Settings& settings);

        bool Held(ui::options::OptionCommand command) const override;
        std::uint32_t Glyph(ui::options::OptionCommand command) const override;
        bool Held(std::string_view key, std::int32_t button) const override;
        std::uint32_t Glyph(std::int32_t button, std::string_view key) const override;

    private:
        // The controller's button command is on, as bound.
        std::int32_t Button(ui::options::OptionCommand command) const;

        input::Controls& controls;
        const MenuLegends& legends;
        std::array<input::KeyCode, 2> keys = {};
    };
}
