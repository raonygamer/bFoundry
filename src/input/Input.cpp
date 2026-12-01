#include "Input.hpp"
#include "controls/Bindings.hpp"
#include "controls/MovieInput.hpp"
#include "dualsense/AdaptiveTriggers.hpp"
#include "keyboard/KeyboardMapping.hpp"
#include "settings/InputMenus.hpp"
#include "settings/SettingsMenu.hpp"
#include <blackout/ModAPI.hpp>

bool input::Input::start(const blackout::ModAPI& api)
{

    if (!input::Bindings::publish(api))
        return false;
    if (!input::SettingsMenu::publish(api))
        return false;
    if (!input::KeyboardMapping::publish(api))
        return false;
    if (!input::InputMenus::publish(api))
        return false;
    if (!input::MovieInput::publish(api))
        return false;
    if (!input::AdaptiveTriggers::publish(api))
        return false;
    return true;
}

void input::Input::stop()
{
    input::AdaptiveTriggers::release();
}
