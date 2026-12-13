#pragma once

#include <foundry/Export.hpp>

#include <foundry/display/DisplaySettings.hpp>
#include <foundry/display/PostProcessSampling.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/i18n/LanguageSetting.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/input/settings/InputMenus.hpp>
#include <foundry/interface/ColourVision.hpp>
#include <foundry/interface/FrameCounter.hpp>
#include <foundry/interface/Interface.hpp>
#include <foundry/interface/artwork/IconFiltering.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/interface/prompts/InlinePrompts.hpp>
#include <foundry/interface/prompts/OptionPrompts.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/text/ScalableFonts.hpp>

#include <filesystem>
#include <memory>
#include <optional>

#include <runner/Sound.hpp>

namespace runner
{
    class Input;
    class Presentation;
}

namespace foundry::fixes
{
    class FilmUpdate;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;
}

namespace foundry::ui::options
{
    class OptionCatalog;
    struct OptionPage;
}

namespace foundry::i18n
{
    class Internationalization;
}

namespace foundry
{
    // What the runtime adds to the game beyond fixing it, each as its settings ask: placed
    // as it is made, before the title runs, and removed as it is destroyed. Like the fixes,
    // each checks the game's code where it changes it, and is left out where it differs.
    // Each that is placed adds its settings to the options menu, which changes them while
    // the game runs; they are saved as its page closes.
    class FOUNDRY_API Features
    {
    public:
        // settingsPath is the runtime's settings file, which gains the settings it lacks. The
        // pages added to options refer to the features, which must outlive the menu.
        // presenter, soundOutput and input are bRunner's, or null where it shows no frames,
        // plays no sound or reads no input.
        // localization takes the language chosen, which it must not use past the features. assets
        // is the runtime's package's assets folder.
        Features(bjit::guest::Machine& machine, runner::Presentation* presenter, runner::Sound* soundOutput, runner::Input* input, ui::FrontEndUpdate& frontEnd, ui::FrameEnd& frameEnd, fixes::FilmUpdate& films, i18n::Internationalization& localization, const std::filesystem::path& settingsPath, const std::filesystem::path& assets, ui::options::OptionCatalog& options);
        ~Features();

        interface::Interface& GetInterface() noexcept
        {
            return interface;
        }

        const interface::Interface& GetInterface() const noexcept
        {
            return interface;
        }

        // The keyboard, mouse and controllers as the game reads them; none where the game's
        // controllers could not be taken over.
        input::Controls* GetControls() noexcept
        {
            return controls ? &*controls : nullptr;
        }

        // How the options pages' commands are pressed and shown; none without controls.
        interface::OptionPrompts* GetOptionPrompts() noexcept
        {
            return optionPrompts ? &*optionPrompts : nullptr;
        }

        // How bRunner shows the game; none without its presentation.
        display::DisplaySettings* GetDisplay() noexcept
        {
            return display ? &*display : nullptr;
        }

        interface::PromptAtlas& GetAtlas() noexcept
        {
            return atlas;
        }

        // The runtime's developer font (JetBrains Mono), for its own tools' text; none where it
        // could not be read.
        text::NativeFont* GetDeveloperFont() noexcept
        {
            return developerFont.get();
        }

        // The runtime's own settings.
        Settings& GetSettings() noexcept
        {
            return settings;
        }

    private:
        void SetPauseUnfocused(bool pausing);
        // TEXT, under INTERFACE, onto page.
        void AddTextRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        // ICONS, under INTERFACE, onto page.
        void AddIconRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        void SetSpeakerMode(runner::SpeakerMode mode);

        Settings settings;
        i18n::Internationalization& texts;
        i18n::LanguageSetting language;
        runner::Presentation* presentation;
        runner::Sound* sound;
        runner::SpeakerMode speakerMode = runner::SpeakerMode::Automatic;
        // Where and how bRunner shows the game.
        std::optional<display::DisplaySettings> display;
        std::optional<display::PostProcessSampling> sampling;
        std::optional<text::ScalableFonts> fonts;
        bool pauseUnfocused = true;
        interface::ColourVision colourVision;
        interface::FrameCounter frameCounter;
        interface::PromptAtlas atlas;
        // Before the interface, whose scenes draw in it.
        std::unique_ptr<text::NativeFont> developerFont;
        // After the atlas, so that it goes first.
        std::optional<interface::IconFiltering> icons;
        interface::Interface interface;
        std::optional<input::Controls> controls;
        std::optional<input::InputMenus> inputMenus;
        std::optional<interface::InlinePrompts> prompts;
        std::optional<interface::OptionPrompts> optionPrompts;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup hooks;
    };
}
