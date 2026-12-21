#include <foundry/mods/ModImports.hpp>

#include <foundry/mods/ModManager.hpp>

#include <foundry/Logger.hpp>

#include <runner/platform/Window.hpp>

#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

namespace foundry::mods
{
    ModImports::ModImports(ModManager& modManager, runner::platform::Window* dialogWindow) :
        manager(modManager),
        window(dialogWindow)
    {
    }

    ModImports::~ModImports()
    {
        // A package being read finishes, its folder going with it.
        std::future<std::unique_ptr<PackageImport>> reading;
        {
            const std::lock_guard lock(shared->Mutex);
            reading = std::move(shared->Reading);
        }
        if (reading.valid())
        {
            reading.wait();
        }
    }

    void ModImports::Choose()
    {
        {
            const std::lock_guard lock(shared->Mutex);
            if (!window || shared->Choosing || shared->Reading.valid() || shared->Pending)
            {
                return;
            }
            shared->Choosing = true;
        }
        // Read against the mods and the choices as they are now.
        const std::weak_ptr<Shared> weakState = shared;
        const bool shown = window->ChooseFile("Import bFoundry mods", { { "bFoundry packages", "bmod;bpack" } }, [weakState, mods = manager.GetFolder(), runtime = manager.GetRuntimeManifest(), preferences = manager.GetPreferences()](std::filesystem::path file)
        {
            const std::shared_ptr<Shared> state = weakState.lock();
            if (!state)
            {
                return;
            }
            const std::lock_guard lock(state->Mutex);
            state->Choosing = false;
            if (file.empty())
            {
                return;
            }
            state->Message = "Reading package...";
            state->Reading = std::async(std::launch::async, [file = std::move(file), mods, runtime, preferences]
            {
                return PackageImport::Prepare(file, mods, runtime, preferences);
            });
        });
        if (!shown)
        {
            const std::lock_guard lock(shared->Mutex);
            shared->Choosing = false;
        }
    }

    std::optional<std::string> ModImports::Poll()
    {
        std::optional<std::string> message;
        std::future<std::unique_ptr<PackageImport>> reading;
        {
            const std::lock_guard lock(shared->Mutex);
            if (!shared->Message.empty())
            {
                message = std::exchange(shared->Message, {});
            }
            if (!shared->Reading.valid() || shared->Reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                return message;
            }
            reading = std::move(shared->Reading);
        }
        try
        {
            auto package = reading.get();
            if (package->GetSummary().empty())
                return "Same or newer version installed";
            const std::uint32_t count = Offer(std::move(package));
            message = count != 0 ? std::format("{} imported", count) : std::string();
        }
        catch (const std::exception& failure)
        {
            Logger::Warn("mods: import failed: {}", failure.what());
            message = failure.what();
        }
        return message;
    }

    std::vector<std::string> ModImports::GetPreview() const
    {
        const std::lock_guard lock(shared->Mutex);
        return shared->Pending ? shared->Pending->GetSummary() : std::vector<std::string>();
    }

    std::string ModImports::Finish(bool accept)
    {
        std::unique_ptr<PackageImport> package;
        {
            const std::lock_guard lock(shared->Mutex);
            package = std::move(shared->Pending);
        }
        if (!package || !accept)
        {
            return {};
        }
        try
        {
            return std::format("{} imported", Commit(*package));
        }
        catch (const std::exception& failure)
        {
            Logger::Warn("mods: import failed: {}", failure.what());
            return failure.what();
        }
    }

    std::uint32_t ModImports::Offer(std::unique_ptr<PackageImport> package)
    {
        if (package->NeedsConfirmation())
        {
            const std::lock_guard lock(shared->Mutex);
            if (shared->Pending)
            {
                throw std::runtime_error("Finish the current import first");
            }
            shared->Pending = std::move(package);
            return 0;
        }
        return Commit(*package);
    }

    std::uint32_t ModImports::Commit(PackageImport& package)
    {
        ModPreferences chosen = manager.GetPreferences();
        const std::uint32_t count = package.Commit(chosen);
        if (count != 0)
        {
            manager.Installed();
        }
        return count;
    }
}
