#include "Runtime.hpp"

#include <bjit/Recompiler.hpp>

#include <utility>

namespace blackout
{
    Runtime::Runtime(brunner::RunnerContext& runner, const std::filesystem::path& mods, mods::Manifest manifest) :
        m_Fixes(*runner.Recompiler, runner.Options.ConsoleTiming),
        m_Features(*runner.Recompiler, mods / "data" / manifest.ID / "settings.json"),
        m_Mods(runner, mods, std::move(manifest))
    {
        m_Mods.start();
    }
}
