#include "Baseline.hpp"
#include "audio/Audio.hpp"
#include "cinematics/Cinematics.hpp"
#include "core/Core.hpp"
#include "decoders/Decoders.hpp"
#include "display/Display.hpp"
#include "i18n/Internationalization.hpp"
#include "input/Input.hpp"
#include "input/controls/MovieInput.hpp"
#include "input/desktop/DesktopWindow.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "interface/Interface.hpp"
#include "interface/artwork/PromptAtlas.hpp"
#include "interface/focus/FocusPause.hpp"
#include "interface/prompts/MenuArtwork.hpp"
#include "interface/prompts/MenuLegends.hpp"
#include "preview/Preview.hpp"
#include "runtime/browser/Browser.hpp"
#include "runtime/mods/lifecycle/GameFrames.hpp"
#include "runtime/mods/menu/ModManagement.hpp"
#include "runtime/mods/preferences/ModStorage.hpp"
#include "runtime/mods/preferences/SharedPreferences.hpp"
#include "simulation/Simulation.hpp"
#include "symbols/Symbols.hpp"
#include "textures/Textures.hpp"
#include "truetype/TrueType.hpp"
#include "ui/UI.hpp"

namespace runtime
{
    bool Baseline::start(const blackout::ModAPI& api, const blackout::GuestProbes& probes)
    {
        auto ready = [&](bool success, const char* failure)
        {
            if (!success)
                api.log(failure);
            return success;
        };
        if (!blackout::bindGuestMemory(api) || !mods::SharedPreferences::start(api) || !input::DesktopWindow::start(api))
            return false;
        if (!presentation::PromptAtlas::instance().start(api))
            api.log("Prompt artwork unavailable. Using button labels.");
        return api.publishService(blackout::ModDataService, &mods::ModStorage::directories()) && api.publishService(blackout::JSONPreferencesService, &mods::ModStorage::service()) &&
               ready(core::Core::start(api), "Core initialization failed") &&
               ready(symbols::Symbols::start(api), "Symbol registration failed") &&
               api.publishService(blackout::SpriteFontService, &presentation::PromptAtlas::font()) &&
               api.publishService(blackout::SpriteAtlasService, &presentation::PromptAtlas::names()) &&
               ready(presentation::MenuArtwork::publish(api), "Menu artwork initialization failed") &&
               ready(ui::UI::start(api), "UI initialization failed") &&
               ready(preview::Preview::start(api), "Preview initialization failed") &&
               ready(localization::Internationalization::start(api), "Localization initialization failed") &&
               ready(audio::Audio::start(api, presentation::FocusPause::state()), "Audio initialization failed") &&
               ready(display::Display::start(api), "Display initialization failed") &&
               ready(input::Input::start(api), "Input initialization failed") &&
               ready(simulation::Simulation::start(api, probes, input::AdaptiveTriggers::weaponEvents()), "Simulation initialization failed") &&
               ready(presentation::Interface::start(api), "Interface initialization failed") &&
               ready(fonts::TrueType::start(api), "TrueType initialization failed") &&
               ready(decoders::Decoders::start(api), "Decoder initialization failed") &&
               ready(cinematics::Cinematics::start(api, input::MovieInput::commands()), "Cinematic initialization failed") &&
               ready(textures::Textures::start(api), "Texture initialization failed") &&
               api.publishService(blackout::ModImportService, &mods::ModManagement::imports()) &&
               api.publishService("menu.mods.2", &mods::ModManagement::service()) &&
               api.publishService(blackout::ModsMenuService, &mods::ModManagement::service()) && Browser::publish(api) && mods::GameFrames::start(api);
    }

    void Baseline::event(const blackout::EventInfo* event)
    {
        if (!event)
            return;
        if (event->Type == blackout::Event::Shutdown)
        {
            presentation::FocusPause::stop();
            cinematics::Cinematics::stop();
            textures::Textures::stop();
            preview::Preview::stop();
        }
        localization::Internationalization::event(*event);
        fonts::TrueType::event(*event);
        input::Input::event(*event);
        if (event->Type == blackout::Event::Frame)
            presentation::MenuLegends::update();
    }

    void Baseline::stop()
    {
        preview::Preview::stop();
        textures::Textures::stop();
        cinematics::Cinematics::stop();
        fonts::TrueType::stop();
        presentation::Interface::stop();
        input::Input::stop();
        display::Display::stop();
        localization::Internationalization::stop();
        ui::UI::stop();
        input::DesktopWindow::stop();
    }
}
