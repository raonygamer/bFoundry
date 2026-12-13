#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Mod.hpp>
#include <runner/RuntimeModule.hpp>

#include <exception>
#include <memory>

namespace
{
    std::unique_ptr<foundry::Runtime> Runtime; ///< Runtime instance owned from successful startup through Stop.

    /// Checks bRunner's context and the runtime manifest, then starts the runtime and reports its timing policy.
    ///
    /// @param runner Context kept alive by bRunner through Stop.
    /// @param mods Directory of installed packages.
    /// @param own Directory containing this runtime's mod.json.
    /// @return False for an incompatible context, unreadable manifest or startup exception.
    bool Start(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own)
    {
        if (runner.Version != runner::Context::CurrentVersion || !runner.Machine || !runner.Log)
        {
            return false;
        }
        foundry::SetRunner(runner);
        foundry::detail::InitializeLog("runtime", runner.Log);
        std::expected<foundry::mods::Manifest, std::string> manifest = foundry::mods::Manifest::Read(own / "mod.json");
        if (!manifest)
        {
            foundry::Logger::Error("mod.json: {}", manifest.error());
            return false;
        }
        try
        {
            Runtime = std::make_unique<foundry::Runtime>(runner, mods, own, std::move(*manifest));
        }
        catch (const std::exception& error)
        {
            foundry::Logger::Error("runtime: start failed: {}", error.what());
            return false;
        }
        runner.FrameTime = Runtime->UsesFrameTime();
        return true;
    }

    /// Destroys the runtime and stops its mods once the title has stopped.
    void Stop()
    {
        Runtime.reset();
    }

    /// Static interface returned for a matching bRunner runtime ABI.
    constexpr runner::RuntimeModule Module = { runner::RuntimeABIVersion, sizeof(runner::RuntimeModule), &Start, &Stop };
}

/// Queries this library for the runtime ABI used by bRunner.
///
/// @param version ABI revision requested by the loader.
/// @return Library-owned callback table, or null for an unsupported version.
FOUNDRY_EXPORT const runner::RuntimeModule* RunnerQueryRuntime(std::uint32_t version)
{
    return version == Module.Version ? &Module : nullptr;
}
