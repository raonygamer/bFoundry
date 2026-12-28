#include <foundry/host/Run.hpp>
#ifdef _WIN32
#include <foundry/updates/windows/RunnerInstallation.hpp>
#endif
#ifndef __ANDROID__
#include <foundry/host/platform/GamePicker.hpp>
#endif

#include <foundry/Mod.hpp>
#include <foundry/host/platform/Paths.hpp>

#include <runner/Log.hpp>
#include <runner/RuntimeModule.hpp>

#include <memory>
#include <utility>

namespace
{
    /// Owns the selected package and its options until bRunner supplies a loaded title.
    class Session final : public runner::RuntimeSession
    {
    public:
        /// @param package Validated runtime manifest.
        explicit Session(foundry::mods::Manifest package) :
            manifest(std::move(package))
        {
        }

        /// @param launch Bootstrap options and optional game path.
        /// @return Whether to start, or a diagnostic if the options are invalid.
        std::expected<bool, std::string> Prepare(runner::Launch& launch) override
        {
#ifdef _WIN32
            if (foundry::updates::FinishWindowsUpdate(launch))
                return false;
#endif
            auto parsed = foundry::host::LaunchOptions::Parse(launch.RuntimeArguments);
            if (!parsed)
            {
                return std::unexpected(parsed.error());
            }
            options = *parsed;
            if (launch.Options.Debugger)
            {
                options.TranslationRules = false;
            }
            for (const auto& adopted : foundry::host::platform::AdoptBlackoutData())
            {
                runner::LogLine("data: moved to {}", adopted.string());
            }
#ifndef __ANDROID__
            if (!options.Headless && !launch.GameGiven && !foundry::host::platform::PickGame(launch.Options.Game))
            {
                return false;
            }
#endif
            return true;
        }

        /// @param context Recompiler and kernel bound to the loaded title.
        /// @return Exit code after service shutdown.
        int Run(runner::Context& context) override
        {
            return foundry::host::Run(context, options, std::move(manifest));
        }

    private:
        foundry::mods::Manifest manifest;     ///< Selected package, moved into the mod manager on launch.
        foundry::host::LaunchOptions options; ///< Runtime flags parsed before loading the title.
    };

    /// @param directory Installation directory of this module.
    /// @return A session for this package or the reason the loader should try another copy.
    std::expected<std::unique_ptr<runner::RuntimeSession>, std::string> Create(const runner::package::Path& directory)
    {
        auto manifest = foundry::mods::Manifest::Read(directory / "mod.json");
        if (!manifest)
        {
            return std::unexpected(manifest.error());
        }
        if (!manifest->IsRuntime || manifest->ID != FOUNDRY_MOD_ID || manifest->Namespace != FOUNDRY_MOD_NAMESPACE || manifest->VersionText != FOUNDRY_MOD_VERSION || manifest->APIVersion != foundry::ModABIVersion)
        {
            return std::unexpected("mod.json does not match the installed bFoundry library");
        }
        return std::make_unique<Session>(std::move(*manifest));
    }

    /// ABI descriptor used by bRunner to select a compatible runtime before opening the image.
    constexpr runner::RuntimeModule Module{
        runner::RuntimeABIVersion, sizeof(runner::RuntimeModule), runner::Context::CurrentVersion, &foundry::host::Options::GetUsage, &Create
    };
}

/// Queries this library for the runtime ABI used by bRunner.
///
/// @param version ABI revision requested by the loader.
/// @return Library-owned callback table, or null for an unsupported version.
FOUNDRY_EXPORT const runner::RuntimeModule* RunnerQueryRuntime(std::uint32_t version)
{
    return version == Module.Version ? &Module : nullptr;
}
