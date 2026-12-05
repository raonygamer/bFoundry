#include "Runtime.hpp"

#include "symbols/GameSymbols.hpp"

#include <bjit/Recompiler.hpp>

#include <utility>

namespace blackout
{
    Runtime::Runtime(brunner::RunnerContext& runner, const std::filesystem::path& mods, mods::Manifest manifest) :
        m_Fixes(*runner.Recompiler, symbols::nameGame(*runner.Recompiler, m_OwnSymbols), runner.Options.ConsoleTiming),
        m_FrontEnd(*runner.Recompiler),
        m_Features(*runner.Recompiler, runner.Presentation, runner.Input, m_Symbols, m_FrontEnd, mods / "data" / manifest.ID / "settings.json", m_Options),
        m_OptionsMenu(*runner.Recompiler, m_Symbols, m_FrontEnd, m_Options, m_Features.interface().selector()),
        m_TitleMenu(*runner.Recompiler, m_Symbols, m_FrontEnd, runner.Presentation),
        m_Mods(runner, mods, std::move(manifest), m_Symbols)
    {
        m_Mods.start();
    }
}
