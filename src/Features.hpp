#pragma once

#include "hooks/OwnedHookGroup.hpp"
#include "interface/Interface.hpp"
#include "settings/Settings.hpp"

#include <blackout/GSymbol.hpp>

#include <filesystem>

namespace blackout::ui::options
{
    class OptionCatalog;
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
        Features(bjit::Recompiler& recompiler, const GSymbolTable& symbols, const std::filesystem::path& settings, ui::options::OptionCatalog& options);

        const interface::Interface& interface() const noexcept
        {
            return m_Interface;
        }

    private:
        hooks::OwnedHookGroup m_Hooks;
        Settings m_Settings;
        interface::Interface m_Interface;
    };
}
