#include "interface/prompts/ControllerArtwork.hpp"

#include "input/controls/ActiveDevice.hpp"
#include "input/controls/Bindings.hpp"

#include <array>
#include <optional>

namespace blackout::interface
{
    namespace
    {
        // The console's controller's buttons, by its order, as an Xbox controller labels them.
        constexpr std::array<ButtonPrompt, 16> XboxButtons = { {
            { "A", "button-a" },
            { "B", "button-b" },
            { "X", "button-x" },
            { "Y", "button-y" },
            { "RB", "RB" },
            { "LB", "LB" },
            { "LT", "LT" },
            { "RT", "RT" },
            { "UP", "xbox-dpad-u" },
            { "DOWN", "xbox-dpad-d" },
            { "LEFT", "xbox-dpad-l" },
            { "RIGHT", "xbox-dpad-r" },
            { "START", "start" },
            { "BACK", "select" },
            { "LS", "analog-l-cl" },
            { "RS", "analog-r-cl" },
        } };

        // The analog buttons, as a PlayStation controller labels them.
        constexpr std::array<ButtonPrompt, 8> SonyButtons = { {
            { "CROSS", "button-cross" },
            { "CIRCLE", "button-circle" },
            { "SQUARE", "button-square" },
            { "TRIANGLE", "button-triangle" },
            { "R1", "R1" },
            { "L1", "L1" },
            { "L2", "L2" },
            { "R2", "R2" },
        } };

        // The analog buttons, as a Nintendo controller labels them, its faces swapped.
        constexpr std::array<ButtonPrompt, 8> NintendoButtons = { {
            { "B", "button-b" },
            { "A", "button-a" },
            { "Y", "button-y" },
            { "X", "button-x" },
            { "R", "R" },
            { "L", "L" },
            { "ZL", "ZL" },
            { "ZR", "ZR" },
        } };

        constexpr std::int32_t StartButton = 12;
        constexpr std::int32_t BackButton = 13;
        constexpr std::int32_t LeftThumb = 14;
        constexpr std::int32_t RightThumb = 15;
        // The pad's up, which a footer shows as the pad's up and down.
        constexpr std::int32_t PadUp = 8;
        constexpr std::uint32_t PortCount = 4;
    }

    ButtonPrompt ControllerArtwork::resolve(brunner::ControllerFamily family, std::int32_t button) noexcept
    {
        using enum brunner::ControllerFamily;
        if (button < 0 || static_cast<std::size_t>(button) >= XboxButtons.size())
        {
            return {};
        }
        const auto index = static_cast<std::size_t>(button);
        if (family == Nintendo)
        {
            if (index < NintendoButtons.size())
            {
                return NintendoButtons[index];
            }
            if (button == StartButton)
            {
                return { "+", "button-plus" };
            }
            if (button == BackButton)
            {
                return { "-", "button-minus" };
            }
        }
        if (family == DualSense || family == PlayStation)
        {
            if (index < SonyButtons.size())
            {
                return SonyButtons[index];
            }
            switch (button)
            {
            case LeftThumb:
                return { "L3", "analog-l-cl" };
            case RightThumb:
                return { "R3", "analog-r-cl" };
            case StartButton:
                return { "OPTIONS", family == DualSense ? "button-options-ps5" : "button-options-ps" };
            case BackButton:
                return family == DualSense ? ButtonPrompt{ "CREATE", "button-share-ps5" } : ButtonPrompt{ "SHARE", "button-share-ps" };
            default:
                break;
            }
        }
        return XboxButtons[index];
    }

    brunner::ControllerFamily ControllerArtwork::family() const noexcept
    {
        const std::uint32_t used = m_Device.selectedGamepad();
        std::optional<brunner::ControllerFamily> first;
        for (std::uint32_t port = 0; port < PortCount; port++)
        {
            const brunner::ControllerInfo info = m_Input.controller(port);
            if (info.Device == 0)
            {
                continue;
            }
            if (info.Device == used)
            {
                return info.Family;
            }
            if (!first)
            {
                first = info.Family;
            }
        }
        return first.value_or(brunner::ControllerFamily::Generic);
    }

    ButtonPrompt ControllerArtwork::physical(std::int32_t button) const noexcept
    {
        return resolve(family(), button);
    }

    ButtonPrompt ControllerArtwork::action(std::int32_t action) const
    {
        return physical(m_Bindings.layout().physical(action));
    }

    std::string_view ControllerArtwork::legend(std::int32_t button, std::string_view key, bool keyboard) const noexcept
    {
        if (keyboard)
        {
            return key;
        }
        return button == PadUp ? "xbox-dpad-ud" : physical(button).Icon;
    }
}
