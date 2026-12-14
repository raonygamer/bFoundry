#include <foundry/interface/prompts/OptionPrompts.hpp>

#include <foundry/input/Controls.hpp>
#include <foundry/interface/prompts/MenuLegends.hpp>
#include <foundry/settings/Settings.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace foundry::interface
{
    /// Default input settings and action numbers for the options page.
    namespace
    {
        /// Keyboard setting and controller action for one options command.
        struct CommandInput
        {
            std::string_view Setting; ///< Interface configuration key to read.
            std::string_view Key;     ///< Fallback desktop key name.
            /// The game's action whose button it is on: X's and Y's.
            std::int32_t Action;
        };

        /// By OptionCommand's order.
        constexpr std::array<CommandInput, 2> Inputs = { { { "menu_apply_key", "F", 2 }, { "menu_defaults_key", "R", 3 } } };
    }

    OptionPrompts::OptionPrompts(input::Controls& playerControls, const MenuLegends& menuLegends, Settings& settings) :
        controls(playerControls),
        legends(menuLegends)
    {
        for (std::size_t index = 0; index < Inputs.size(); ++index)
        {
            keys[index] = input::DesktopKeys::Code(settings.Text("interface", Inputs[index].Setting, Inputs[index].Key));
            if (keys[index] == 0)
            {
                keys[index] = input::DesktopKeys::Code(Inputs[index].Key);
            }
        }
    }

    std::int32_t OptionPrompts::Button(ui::options::OptionCommand command) const
    {
        return controls.GetBindings().GetLayout().Physical(Inputs[static_cast<std::size_t>(command)].Action);
    }

    bool OptionPrompts::Held(ui::options::OptionCommand command) const
    {
        return controls.GetKeys().Held(keys[static_cast<std::size_t>(command)]) || controls.GetPorts().Held(Button(command));
    }

    std::uint32_t OptionPrompts::Glyph(ui::options::OptionCommand command) const
    {
        return legends.Glyph(Button(command), Key(command));
    }

    std::string OptionPrompts::Key(ui::options::OptionCommand command) const
    {
        return "K:" + controls.GetKeys().Label(keys[static_cast<std::size_t>(command)]);
    }

    bool OptionPrompts::Held(std::string_view key, std::int32_t button) const
    {
        return controls.GetKeys().Held(input::DesktopKeys::Code(key)) || controls.GetPorts().Held(button);
    }

    std::uint32_t OptionPrompts::Glyph(std::int32_t button, std::string_view key) const
    {
        return legends.Glyph(button, key);
    }
}
