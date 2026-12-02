#include "InputMenus.hpp"
#include "../controls/Bindings.hpp"
#include "../dualsense/TriggerSettings.hpp"
#include "../keyboard/KeyboardMapping.hpp"
#include "../motion/GyroSettings.hpp"
#include "ControllerSettings.hpp"
#include "KeyboardSettings.hpp"
#include "i18n/game/RetailText.hpp"
#include <blackout/MenuItem.hpp>
#include <blackout/OptionGroup.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SetupOptions.hpp>

namespace input
{
    const blackout::PreferenceFile* InputMenus::s_File{};

    void InputMenus::resetKeyboard()
    {
        KeyboardSettings::controls().reset();
        KeyboardMapping::reset();
        s_File->save();
    }

    void InputMenus::resetController()
    {
        ControllerSettings::controls().reset();
        GyroSettings::controls().reset();
        TriggerSettings::controls().reset();
        Bindings::reset();
        s_File->save();
    }

    bool InputMenus::publish(const blackout::ModAPI& api)
    {
        constexpr std::uint32_t inputSetupID = 0x9EECB8E3;
        if (!localization::RetailText::instance().bind(inputSetupID, "blackout-input/control_setup"))
            return false;
        blackout::ServiceRef<blackout::PreferenceFile> file(api, blackout::PreferenceFileService);
        if (!file)
            return false;
        s_File = &*file;
        static constexpr blackout::OptionLink s_Keyboard[]{
            { "blackout-input/mouse", "input.screen.mouse.1" }, { "blackout-input/keyboard", "input.screen.keyboard.1" }, { "blackout-input/restore_defaults", nullptr, resetKeyboard }
        };
        static constexpr blackout::OptionLink s_Controller[]{
            { "GENERAL", "input.screen.controller.1" }, { "blackout-input/adaptive_triggers", "input.screen.triggers.1" }, { "blackout-input/button_bindings", "input.screen.bindings.1" }, { "blackout-input/gyro", "input.screen.gyro.1" }, { "blackout-input/restore_defaults", nullptr, resetController }
        };
        static constexpr blackout::OptionLink s_Input[]{
            { "blackout-input/mouse_and_keyboard", "input.menu.keyboard.1" }, { "blackout-input/controller", "input.menu.controller.1" }
        };
        static constexpr blackout::OptionsEntry s_ControlEntry{ "blackout-input/control_setup", blackout::ControlSetupOptions, 4 };

        return blackout::OptionGroup<s_Keyboard>::publishScreen(api, s_Input[0].Label, s_Input[0].Screen) && blackout::OptionGroup<s_Controller>::publishScreen(api, s_Input[1].Label, s_Input[1].Screen) && blackout::OptionGroup<s_Input>::publishScreen(api, s_ControlEntry.Title, s_ControlEntry.Screen) && api.publishService((blackout::optionsPagePrefix("PauseMenuOptionXbox") + "control").c_str(), &s_ControlEntry);
    }
}
