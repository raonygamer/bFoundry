#include "Display.hpp"
#include "camera/CameraLens.hpp"
#include "settings/DisplayMenu.hpp"

bool display::Display::start(const blackout::ModAPI& api)
{
    return display::CameraLens::publish(api) && display::DisplayMenu::publish(api);
}
