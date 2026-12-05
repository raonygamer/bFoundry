#include "Runtime.hpp"

#include "game/CodeSearch.hpp"
#include "symbols/GameSymbols.hpp"

#include <bjit/Recompiler.hpp>
#include <blackout/Title.hpp>

#include <utility>

namespace blackout
{
    Runtime::Runtime(brunner::RunnerContext& runner, const std::filesystem::path& mods, mods::Manifest manifest) :
        m_Fixes(*runner.Recompiler, runner.Options.ConsoleTiming),
        m_Features(*runner.Recompiler, mods / "data" / manifest.ID / "settings.json"),
        m_Mods(runner, mods, std::move(manifest), m_Symbols)
    {
        detail::initialize(*runner.Recompiler, m_OwnSymbols);
        symbols::defineGameSymbols(game::CodeSearch(*runner.Recompiler), m_OwnSymbols);
        m_Mods.start();
    }
}
