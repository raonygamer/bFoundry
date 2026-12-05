#include <blackout/Runner.hpp>
#include <blackout/Runtime.hpp>

#include <blackout/Logger.hpp>
#include <blackout/Mod.hpp>
#include <brunner/RuntimeModule.hpp>

#include <exception>
#include <memory>

namespace
{
    std::unique_ptr<blackout::Runtime> s_Runtime;

    bool start(brunner::RunnerContext& runner, const std::filesystem::path& mods, const std::filesystem::path& own)
    {
        if (runner.Version != brunner::RunnerContext::CurrentVersion || !runner.Recompiler || !runner.Log)
        {
            return false;
        }
        blackout::setRunner(runner);
        blackout::detail::initializeLog("runtime", runner.Log);
        std::expected<blackout::mods::Manifest, std::string> manifest = blackout::mods::Manifest::read(own / "mod.json");
        if (!manifest)
        {
            blackout::Logger::error("its mod.json {}", manifest.error());
            return false;
        }
        try
        {
            s_Runtime = std::make_unique<blackout::Runtime>(runner, mods, own, std::move(*manifest));
        }
        catch (const std::exception& error)
        {
            blackout::Logger::error("{}", error.what());
            return false;
        }
        runner.FrameTime = s_Runtime->frameTime();
        return true;
    }

    void stop()
    {
        s_Runtime.reset();
    }

    constexpr brunner::RuntimeModule Module = { brunner::RuntimeABIVersion, sizeof(brunner::RuntimeModule), &start, &stop };
}

BLACKOUT_EXPORT const brunner::RuntimeModule* BlackoutQueryRuntime(std::uint32_t version)
{
    return version == Module.Version ? &Module : nullptr;
}
