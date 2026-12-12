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
        // settings is the runtime's settings file, which gains the settings it lacks. The
        // pages added to options refer to the features, which must outlive the menu.
        // presentation, sound and input are bRunner's, or null where it shows no frames,
        // plays no sound or reads no input.
        // texts takes the language chosen, which it must not use past the features. assets
        // is the runtime's package's assets folder.
        Features(bjit::guest::Machine& recompiler, runner::Presentation* presentation, runner::Sound* sound, runner::Input* input, ui::FrontEndUpdate& frontEnd, ui::FrameEnd& frameEnd, fixes::FilmUpdate& films, i18n::Internationalization& texts, const std::filesystem::path& settings, const std::filesystem::path& assets, ui::options::OptionCatalog& options);
        ~Features();

        interface::Interface& interface() noexcept
        {
            return m_Interface;
        }

        const interface::Interface& interface() const noexcept
        {
            return m_Interface;
        }

        // The keyboard, mouse and controllers as the game reads them; none where the game's
        // controllers could not be taken over.
        input::Controls* controls() noexcept
        {
            return m_Controls ? &*m_Controls : nullptr;
        }

        // How the options pages' commands are pressed and shown; none without controls.
        interface::OptionPrompts* optionPrompts() noexcept
        {
            return m_OptionPrompts ? &*m_OptionPrompts : nullptr;
        }

        // How bRunner shows the game; none without its presentation.
        display::DisplaySettings* display() noexcept
        {
            return m_Display ? &*m_Display : nullptr;
        }

        interface::PromptAtlas& atlas() noexcept
        {
            return m_Atlas;
        }

        // The runtime's developer font (JetBrains Mono), for its own tools' text; none where it
        // could not be read.
        text::NativeFont* developerFont() noexcept
        {
            return m_DeveloperFont.get();
        }

        // The runtime's own settings.
        Settings& settings() noexcept
        {
            return m_Settings;
        }

    private:
        void setPauseUnfocused(bool pausing);
        // TEXT, under INTERFACE, onto page.
        void addTextRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        // ICONS, under INTERFACE, onto page.
        void addIconRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        void setSpeakerMode(runner::SpeakerMode mode);

        Settings m_Settings;
        i18n::Internationalization& m_Texts;
        i18n::LanguageSetting m_Language;
        runner::Presentation* m_Presentation;
        runner::Sound* m_Sound;
        runner::SpeakerMode m_SpeakerMode = runner::SpeakerMode::Automatic;
        // Where and how bRunner shows the game.
        std::optional<display::DisplaySettings> m_Display;
        std::optional<display::PostProcessSampling> m_Sampling;
        std::optional<text::ScalableFonts> m_Fonts;
        bool m_PauseUnfocused = true;
        interface::ColourVision m_ColourVision;
        interface::FrameCounter m_FrameCounter;
        interface::PromptAtlas m_Atlas;
        // Before the interface, whose scenes draw in it.
        std::unique_ptr<text::NativeFont> m_DeveloperFont;
        // After the atlas, so that it goes first.
        std::optional<interface::IconFiltering> m_Icons;
        interface::Interface m_Interface;
        std::optional<input::Controls> m_Controls;
        std::optional<input::InputMenus> m_InputMenus;
        std::optional<interface::InlinePrompts> m_Prompts;
        std::optional<interface::OptionPrompts> m_OptionPrompts;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
