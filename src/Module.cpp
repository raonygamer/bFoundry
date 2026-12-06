#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Mod.hpp>
#include <runner/RuntimeModule.hpp>

#include <exception>
#include <filesystem>
#include <memory>
#include <string_view>

namespace
{
    std::unique_ptr<foundry::Runtime> s_Runtime;

    // The runtime kept its data under the id blackout-runtime before it was named bFoundry:
    // the folder moves once, where the runtime has none of its own yet.
    void adoptFormerData(const std::filesystem::path& mods, std::string_view id)
    {
        const std::filesystem::path former = mods / "data" / "blackout-runtime";
        const std::filesystem::path current = mods / "data" / id;
        std::error_code error;
        if (!std::filesystem::is_directory(former, error) || std::filesystem::exists(current, error))
        {
            return;
        }
        std::filesystem::rename(former, current, error);
        if (error)
        {
            foundry::Logger::warn("data: {} not moved to {}: {}", former.string(), current.string(), error.message());
            return;
        }
        foundry::Logger::info("data: moved {} to {}", former.string(), current.string());
    }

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
        adoptFormerData(mods, manifest->ID);
        try
        {
            s_Runtime = std::make_unique<foundry::Runtime>(runner, mods, own, std::move(*manifest));
        }
        catch (const std::exception& error)
        {
            foundry::Logger::error("{}", error.what());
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
