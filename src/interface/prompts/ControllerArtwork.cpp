#include "ControllerArtwork.hpp"
#include "input/controls/Bindings.hpp"
#include <blackout/ServiceRef.hpp>

namespace presentation
{
    namespace
    {
        using Prompt = blackout::ButtonPrompt;
        constexpr Prompt s_Xbox[] = {
            { "A", "button-a" }, { "B", "button-b" }, { "X", "button-x" }, { "Y", "button-y" }, { "RB", "RB" }, { "LB", "LB" }, { "LT", "LT" }, { "RT", "RT" }, { "UP", "xbox-dpad-u" }, { "DOWN", "xbox-dpad-d" }, { "LEFT", "xbox-dpad-l" }, { "RIGHT", "xbox-dpad-r" }, { "START", "start" }, { "BACK", "select" }, { "LS", "analog-l-cl" }, { "RS", "analog-r-cl" }
        };
        constexpr Prompt s_Sony[] = {
            { "CROSS", "button-cross" }, { "CIRCLE", "button-circle" }, { "SQUARE", "button-square" }, { "TRIANGLE", "button-triangle" }, { "R1", "R1" }, { "L1", "L1" }, { "L2", "L2" }, { "R2", "R2" }
        };
        constexpr Prompt s_Nintendo[] = {
            { "B", "button-b" }, { "A", "button-a" }, { "Y", "button-y" }, { "X", "button-x" }, { "R", "R" }, { "L", "L" }, { "ZL", "ZL" }, { "ZR", "ZR" }
        };
    }

    const blackout::ActiveGamepad* ControllerArtwork::s_Active{};
    const blackout::GamepadHardware* ControllerArtwork::s_Legacy{};

    blackout::ButtonPrompt ControllerArtwork::resolve(blackout::GamepadFamily type, int i)
    {
        using enum blackout::GamepadFamily;
        if (static_cast<unsigned>(i) >= std::size(s_Xbox))
            return { "", "" };
        if (type == Nintendo)
        {
            if (i < 8)
                return s_Nintendo[i];
            if (i == 12)
                return { "+", "button-plus" };
            if (i == 13)
                return { "-", "button-minus" };
        }
        if (type == DualSense || type == PlayStation)
        {
            if (i < 8)
                return s_Sony[i];
            if (i == 14)
                return { "L3", "analog-l-cl" };
            if (i == 15)
                return { "R3", "analog-r-cl" };
            if (i == 12)
                return { "OPTIONS", type == DualSense ? "button-options-ps5" : "button-options-ps" };
            if (i == 13)
                return type == DualSense ? Prompt{ "CREATE", "button-share-ps5" } : Prompt{ "SHARE", "button-share-ps" };
        }
        return s_Xbox[i];
    }

    blackout::ButtonPrompt ControllerArtwork::physical(int index)
    {
        if (s_Active)
            return resolve(s_Active->read().Family, index);
        return s_Legacy ? s_Legacy->prompt(index) : resolve(blackout::GamepadFamily::Generic, index);
    }

    blackout::ButtonPrompt ControllerArtwork::action(int index)
    {
        return physical(input::Bindings::layout().physical(index));
    }

    const char* ControllerArtwork::legend(int button, const char* key, bool keyboard)
    {
        if (keyboard)
            return key;
        return button == 8 ? "xbox-dpad-ud" : physical(button).Icon;
    }

    bool ControllerArtwork::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::ActiveGamepad> device(api, blackout::ActiveGamepadService);
        blackout::ServiceRef<blackout::GamepadHardware> old(api, blackout::GamepadHardwareService);
        s_Active = device ? &*device : nullptr;
        s_Legacy = !device && old ? &*old : nullptr;
        static constexpr blackout::GamepadPrompts s_Service{ physical, action };
        return (s_Active || s_Legacy) && api.publishService(blackout::GamepadPromptsService, &s_Service);
    }
}
