#include "Display.hpp"
#include "camera/CameraLens.hpp"
#include "camera/CameraView.hpp"
#include "camera/ViewmodelEffects.hpp"
#include "settings/DisplayMenu.hpp"

bool display::Display::start(const blackout::ModAPI& api)
{
    return CameraLens::publish(api) && CameraView::start(api) && ViewmodelEffects::start(api) && DisplayMenu::publish(api);
}

void display::Display::stop()
{
    CameraView::stop();
}
