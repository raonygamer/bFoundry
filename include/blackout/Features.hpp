#pragma once

#include <blackout/Export.hpp>

#include <blackout/display/DisplaySettings.hpp>
#include <blackout/display/PostProcessSampling.hpp>
#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/i18n/LanguageSetting.hpp>
#include <blackout/input/Controls.hpp>
#include <blackout/input/settings/InputMenus.hpp>
#include <blackout/interface/ColourVision.hpp>
#include <blackout/interface/FrameCounter.hpp>
#include <blackout/interface/Interface.hpp>
#include <blackout/interface/artwork/PromptAtlas.hpp>
#include <blackout/interface/prompts/InlinePrompts.hpp>
#include <blackout/interface/prompts/OptionPrompts.hpp>
#include <blackout/settings/Settings.hpp>
#include <blackout/interface/artwork/IconFiltering.hpp>
#include <blackout/text/ScalableFonts.hpp>

#include <blackout/GSymbol.hpp>

#include <filesystem>
#include <optional>

#include <brunner/Sound.hpp>

namespace brunner
{
    class Input;
    class Presentation;
}

namespace blackout::fixes
{
    class FilmUpdate;
}

namespace blackout::ui
{
    class FrontEndUpdate;
}

namespace blackout::ui::options
{
    class OptionCatalog;
    struct OptionPage;
}

namespace blackout::i18n
{
    class Internationalization;
}

namespace blackout
{
    // What the runtime adds to the game beyond fixing it, each as its settings ask: placed
    // as it is made, before the title runs, and removed as it is destroyed. Like the fixes,
    // each checks the game's code where it changes it, and is left out where it differs.
    // Each that is placed adds its settings to the options menu, which changes them while
    // the game runs; they are saved as its page closes.
    class BLACKOUT_API Features
    {
    public:
        // settings is the runtime's settings file, which gains the settings it lacks. The
        // pages added to options refer to the features, which must outlive the menu.
        // presentation, sound and input are bRunner's, or null where it shows no frames,
        // plays no sound or reads no input.
        // texts takes the language chosen, which it must not use past the features. assets
        // is the runtime's package's assets folder.
        Features(bjit::Recompiler& recompiler, brunner::Presentation* presentation, brunner::Sound* sound, brunner::Input* input, const GSymbolTable& symbols, ui::FrontEndUpdate& frontEnd, fixes::FilmUpdate& films, i18n::Internationalization& texts, const std::filesystem::path& settings, const std::filesystem::path& assets, ui::options::OptionCatalog& options);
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

        interface::PromptAtlas& atlas() noexcept
        {
            return m_Atlas;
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
        void setSpeakerMode(brunner::SpeakerMode mode);

        Settings m_Settings;
        i18n::Internationalization& m_Texts;
        i18n::LanguageSetting m_Language;
        brunner::Presentation* m_Presentation;
        brunner::Sound* m_Sound;
        brunner::SpeakerMode m_SpeakerMode = brunner::SpeakerMode::Automatic;
        // Where and how bRunner shows the game.
        std::optional<display::DisplaySettings> m_Display;
        std::optional<display::PostProcessSampling> m_Sampling;
        std::optional<text::ScalableFonts> m_Fonts;
        bool m_PauseUnfocused = true;
        interface::ColourVision m_ColourVision;
        interface::FrameCounter m_FrameCounter;
        interface::PromptAtlas m_Atlas;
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
