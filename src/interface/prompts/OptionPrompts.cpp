#include <blackout/interface/prompts/OptionPrompts.hpp>

#include <blackout/input/Controls.hpp>
#include <blackout/interface/prompts/MenuLegends.hpp>
#include <blackout/settings/Settings.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace blackout::interface
{
    namespace
    {
        struct CommandInput
        {
            std::string_view Setting;
            std::string_view Key;
            // The game's action whose button it is on: X's and Y's.
            std::int32_t Action;
        };

        // By OptionCommand's order.
        constexpr std::array<CommandInput, 2> Inputs = { { { "menu_apply_key", "F", 2 }, { "menu_defaults_key", "R", 3 } } };
    }

    OptionPrompts::OptionPrompts(input::Controls& controls, MenuLegends& legends, Settings& settings) :
        m_Controls(controls),
        m_Legends(legends)
    {
        for (std::size_t index = 0; index < Inputs.size(); ++index)
        {
            m_Keys[index] = input::DesktopKeys::code(settings.text("interface", Inputs[index].Setting, Inputs[index].Key));
            if (m_Keys[index] == 0)
            {
                m_Keys[index] = input::DesktopKeys::code(Inputs[index].Key);
            }
        }
    }

    std::int32_t OptionPrompts::button(ui::options::OptionCommand command) const
    {
        return m_Controls.bindings().layout().physical(Inputs[static_cast<std::size_t>(command)].Action);
    }

    bool OptionPrompts::held(ui::options::OptionCommand command) const
    {
        return m_Controls.keys().held(m_Keys[static_cast<std::size_t>(command)]) || m_Controls.ports().held(button(command));
    }

    void OptionPrompts::showGlyph(GPointer<apt::CIH> text, ui::options::OptionCommand command)
    {
        m_Legends.show(text, button(command), "K:" + m_Controls.keys().label(m_Keys[static_cast<std::size_t>(command)]));
    }

    bool OptionPrompts::held(std::string_view key, std::int32_t button) const
    {
        return m_Controls.keys().held(input::DesktopKeys::code(key)) || m_Controls.ports().held(button);
    }

    void OptionPrompts::showGlyph(GPointer<apt::CIH> text, std::int32_t button, std::string label)
    {
        m_Legends.show(text, button, std::move(label));
    }

    void OptionPrompts::hideGlyph(GPointer<apt::CIH> text)
    {
        m_Legends.hide(text);
    }
}
