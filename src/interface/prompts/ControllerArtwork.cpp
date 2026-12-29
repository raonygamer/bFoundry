#include <foundry/interface/prompts/ControllerArtwork.hpp>

#include <foundry/input/controls/Bindings.hpp>
#include <foundry/input/controls/ControllerPorts.hpp>

#include <array>

namespace foundry::interface
{
    /// Family-specific labels and console button indices.
    namespace
    {
        /// The console's controller's buttons, by its order, as an Xbox controller labels them.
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

        /// The analog buttons, as a PlayStation controller labels them.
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

        /// The analog buttons, as a Nintendo controller labels them, its faces swapped.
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

        constexpr std::int32_t StartButton = 12; ///< Console index shared by Start, Options and plus.
        constexpr std::int32_t BackButton = 13;  ///< Console index shared by Back, Share, Create and minus.
        constexpr std::int32_t LeftThumb = 14;   ///< Left stick press, labelled L3 on PlayStation.
        constexpr std::int32_t RightThumb = 15;  ///< Right stick press, labelled R3 on PlayStation.
        /// The pad's up, which a footer shows as the pad's up and down.
        constexpr std::int32_t PadUp = 8;
    }

    ButtonPrompt ControllerArtwork::Resolve(foundry::host::ControllerFamily family, std::int32_t button) noexcept
    {
        using enum foundry::host::ControllerFamily;
        if (button >= static_cast<int>(input::PadInput::Click) && button < static_cast<int>(input::PadInput::Count))
        {
            constexpr std::array<std::string_view, static_cast<unsigned>(input::PadInput::Count) - XboxButtons.size()> Names = {
                "PAD CLICK", "MISC", "PADDLE R1", "PADDLE L1", "PADDLE R2", "PADDLE L2",
                "TAP", "DOUBLE TAP", "HOLD", "SWIPE UP", "SWIPE DOWN", "SWIPE LEFT", "SWIPE RIGHT", "TWO-FINGER TAP"
            };
            return { Names[button - XboxButtons.size()], {} };
        }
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

    foundry::host::ControllerFamily ControllerArtwork::GetFamily() const noexcept
    {
        return ports.GetActiveController().Family;
    }

    ButtonPrompt ControllerArtwork::Physical(std::int32_t button) const noexcept
    {
        return Resolve(GetFamily(), button);
    }

    std::string ControllerArtwork::Combination(foundry::host::ControllerFamily family, input::ButtonMask mask)
    {
        std::string text;
        for (auto bits = mask & input::AllButtons; bits; bits &= bits - 1)
        {
            if (!text.empty())
                text += " + ";
            text += Resolve(family, std::countr_zero(bits)).Label;
        }
        return text;
    }

    ButtonPrompt ControllerArtwork::Action(std::int32_t action) const
    {
        const auto mask = bindings.GetButtons(action);
        return std::has_single_bit(mask) ? Physical(std::countr_zero(mask)) : ButtonPrompt();
    }

    std::string_view ControllerArtwork::Legend(std::int32_t button, std::string_view key, bool keyboard) const noexcept
    {
        if (keyboard)
        {
            return key;
        }
        return button == PadUp ? "xbox-dpad-ud" : Physical(button).Icon;
    }
}
