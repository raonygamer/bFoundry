#include "Cinematics.hpp"
#include "decoders/Decoders.hpp"
#include "movie/FilmController.hpp"
#include "movie/FilmQuad.hpp"
#include "movie/MoviePlayback.hpp"
#include "movie/MovieReplacements.hpp"
#include "settings/SettingsMenu.hpp"

bool cinematics::Cinematics::start(const blackout::ModAPI& api, const blackout::MovieCommands& input)
{
    return cinematics::SettingsMenu::publish(api) && FilmController::start(api, input) && FilmQuad::start(api) &&
           MovieReplacements::instance().publish(api) && MoviePlayback::instance().load(api, decoders::Decoders::video());
}

void cinematics::Cinematics::stop()
{
    cinematics::MoviePlayback::instance().unload();
}
