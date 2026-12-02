#include "Input.hpp"
#include "camera/CameraInput.hpp"
#include "controls/ActiveDevice.hpp"
#include "controls/Bindings.hpp"
#include "controls/MovieInput.hpp"
#include "dualsense/AdaptiveTriggers.hpp"
#include "keyboard/KeyboardMapping.hpp"
#include "keyboard/ProfileKeyboard.hpp"
#include "pointer/MenuPointer.hpp"
#include "settings/InputMenus.hpp"
#include "settings/SettingsMenu.hpp"
#include <blackout/ModAPI.hpp>

bool input::Input::start(const blackout::ModAPI& api)
{

    if (!ActiveDevice::publish(api) || !Bindings::publish(api))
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
    return CameraInput::start(api) && MenuPointer::start(api) && ProfileKeyboard::start(api);
}

void input::Input::stop()
{
    ProfileKeyboard::stop();
    MenuPointer::stop();
    CameraInput::stop();
    input::AdaptiveTriggers::release();
}

void input::Input::event(const blackout::EventInfo& info)
{
    AdaptiveTriggers::frame(info);
    ProfileKeyboard::update(info);
}
