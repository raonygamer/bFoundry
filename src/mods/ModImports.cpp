#include <foundry/mods/ModImports.hpp>

#include <foundry/mods/ModManager.hpp>

#include <foundry/Logger.hpp>

#include <foundry/host/platform/Window.hpp>

#include <algorithm>
#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

namespace foundry::mods
{
    ModImports::ModImports(ModManager& modManager, foundry::host::platform::Window* dialogWindow) :
        manager(modManager),
        window(dialogWindow)
    {
    }

    ModImports::~ModImports()
    {
        shared->Stop.request_stop();
        shared->FileStop.request_stop();
        if (shared->Files.valid())
            shared->Files.wait();
        if (shared->Listing.valid())
            shared->Listing.wait();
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

    void ModImports::SetAssets(runner::package::Path folder)
    {
        shared->Assets = std::move(folder);
    }

    void ModImports::RefreshDirectory()
    {
        if (shared->Listing.valid())
            return;
        shared->FileStop.request_stop();
        shared->Profile = 0;
        shared->History.reset();
        shared->Status = "Connecting to mod.io...";
        shared->Listing = std::async(std::launch::async, [mods = manager.GetFolder(), assets = shared->Assets, stop = shared->Stop.get_token()]
        {
            auto directory = ModDirectory::Open(mods, assets);
            auto releases = directory.Browse(stop);
            return Online{ std::move(directory), std::move(releases) };
        });
    }

    bool ModImports::PollDirectory()
    {
        auto& job = shared->Listing;
        if (!job.valid() || job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return false;
        try
        {
            shared->Catalog = job.get();
            shared->Status.clear();
        }
        catch (const std::exception& failure)
        {
            shared->Catalog.reset();
            shared->Status = failure.what();
        }
        return true;
    }

    const std::vector<ModRelease>& ModImports::GetReleases() const noexcept
    {
        static const std::vector<ModRelease> Empty;
        return shared->Catalog ? shared->Catalog->Releases : Empty;
    }

    const std::string& ModImports::GetDirectoryStatus() const noexcept
    {
        return shared->Status;
    }

    const ModHistory* ModImports::PollFiles(std::uint64_t profile)
    {
        auto& job = shared->Files;
        if (!profile || !shared->Catalog || shared->Listing.valid())
            return nullptr;
        if (job.valid())
        {
            if (shared->Profile != profile)
                shared->FileStop.request_stop();
            if (job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return nullptr;
            auto result = job.get();
            if (!shared->FileStop.stop_requested() && shared->Profile == profile)
                shared->History = std::move(result);
        }
        if (shared->Profile == profile && shared->History)
            return &*shared->History;
        shared->History.reset();
        shared->Profile = profile;
        shared->FileStop = std::stop_source();
        job = std::async(std::launch::async, [directory = shared->Catalog->Directory, profile, stop = shared->FileStop.get_token()]
        {
            ModHistory result;
            try
            {
                result.Files = directory.Files(profile, stop);
            }
            catch (const std::exception& failure)
            {
                result.Error = failure.what();
            }
            return result;
        });
        return nullptr;
    }

    bool ModImports::Download(std::uint64_t id)
    {
        const auto& releases = GetReleases();
        const auto it = std::ranges::find(releases, id, &ModRelease::ID);
        const std::lock_guard lock(shared->Mutex);
        if (it == releases.end() || !it->Details->Active.Compatible || shared->Choosing || shared->Reading.valid() || shared->Pending || shared->Listing.valid())
            return false;
        shared->Message = "Downloading...";
        shared->Reading = std::async(std::launch::async, [directory = shared->Catalog->Directory, release = *it, mods = manager.GetFolder(), runtime = manager.GetRuntimeManifest(), preferences = manager.GetPreferences(), stop = shared->Stop.get_token()]
        {
            return PackageImport::PrepareOnline(directory, release, mods, runtime, preferences, stop);
        });
        return true;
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
            if (const auto version = package.GetRuntimeUpdate(); !version.empty())
                shared->RuntimeUpdate = version;
            manager.Installed();
        }
        return count;
    }
}
