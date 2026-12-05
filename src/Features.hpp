#pragma once

#include "hooks/OwnedHookGroup.hpp"
#include "i18n/LanguageSetting.hpp"
#include "input/Controls.hpp"
#include "input/settings/InputMenus.hpp"
#include "interface/ColourVision.hpp"
#include "interface/FrameCounter.hpp"
#include "interface/Interface.hpp"
#include "interface/artwork/PromptAtlas.hpp"
#include "interface/prompts/InlinePrompts.hpp"
#include "settings/Settings.hpp"

#include <blackout/GSymbol.hpp>

#include <filesystem>
#include <optional>

namespace brunner
{
    class Input;
    class Presentation;
}

namespace blackout::ui
{
    class FrontEndUpdate;
}

namespace blackout::ui::options
{
    class OptionCatalog;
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
    class Features
    {
    public:
        // settings is the runtime's settings file, which gains the settings it lacks. The
        // pages added to options refer to the features, which must outlive the menu.
        // presentation and input are bRunner's, or null where it shows no frames or reads
        // no input.
        // texts takes the language chosen, which it must not use past the features. assets
        // is the runtime's package's assets folder.
        Features(bjit::Recompiler& recompiler, brunner::Presentation* presentation, brunner::Input* input, const GSymbolTable& symbols, ui::FrontEndUpdate& frontEnd, i18n::Internationalization& texts, const std::filesystem::path& settings, const std::filesystem::path& assets, ui::options::OptionCatalog& options);
        ~Features();

        const interface::Interface& interface() const noexcept
        {
            return m_Interface;
        }

    private:
        void setPauseUnfocused(bool pausing);

        Settings m_Settings;
        i18n::Internationalization& m_Texts;
        i18n::LanguageSetting m_Language;
        brunner::Presentation* m_Presentation;
        bool m_PauseUnfocused = true;
        interface::ColourVision m_ColourVision;
        interface::FrameCounter m_FrameCounter;
        interface::PromptAtlas m_Atlas;
        interface::Interface m_Interface;
        std::optional<input::Controls> m_Controls;
        std::optional<input::InputMenus> m_InputMenus;
        std::optional<interface::InlinePrompts> m_Prompts;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
