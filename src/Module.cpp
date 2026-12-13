#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Mod.hpp>
#include <runner/RuntimeModule.hpp>

#include <exception>
#include <memory>

namespace
{
    std::unique_ptr<foundry::Runtime> Runtime;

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

    void Stop()
    {
        Runtime.reset();
    }

    constexpr runner::RuntimeModule Module = { runner::RuntimeABIVersion, sizeof(runner::RuntimeModule), &Start, &Stop };
}

FOUNDRY_EXPORT const runner::RuntimeModule* RunnerQueryRuntime(std::uint32_t version)
{
    return version == Module.Version ? &Module : nullptr;
}
