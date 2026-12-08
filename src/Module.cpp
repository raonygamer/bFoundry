#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Mod.hpp>
#include <runner/RuntimeModule.hpp>

#include <exception>
#include <memory>

namespace
{
    std::unique_ptr<foundry::Runtime> s_Runtime;

    bool start(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own)
    {
        if (runner.Version != runner::Context::CurrentVersion || !runner.Recompiler || !runner.Log)
        {
            return false;
        }
        foundry::setRunner(runner);
        foundry::detail::initializeLog("runtime", runner.Log);
        std::expected<foundry::mods::Manifest, std::string> manifest = foundry::mods::Manifest::read(own / "mod.json");
        if (!manifest)
        {
            foundry::Logger::error("mod.json: {}", manifest.error());
            return false;
        }
        try
        {
            s_Runtime = std::make_unique<foundry::Runtime>(runner, mods, own, std::move(*manifest));
        }
        catch (const std::exception& error)
        {
            foundry::Logger::error("runtime: start failed: {}", error.what());
            return false;
        }
        runner.FrameTime = s_Runtime->frameTime();
        return true;
    }

    void stop()
    {
        s_Runtime.reset();
    }

    constexpr runner::RuntimeModule Module = { runner::RuntimeABIVersion, sizeof(runner::RuntimeModule), &start, &stop };
}

FOUNDRY_EXPORT const runner::RuntimeModule* RunnerQueryRuntime(std::uint32_t version)
{
    return version == Module.Version ? &Module : nullptr;
}
