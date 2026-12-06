#include <blackout/mods/ModImports.hpp>

#include <blackout/mods/ModManager.hpp>

#include <blackout/Logger.hpp>

#include <brunner/platform/Window.hpp>

#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

namespace blackout::mods
{
    ModImports::ModImports(ModManager& manager, brunner::platform::Window* window) :
        m_Manager(manager),
        m_Window(window)
    {
    }

    ModImports::~ModImports()
    {
        // A package being read finishes, its folder going with it.
        std::future<std::unique_ptr<PackageImport>> reading;
        {
            const std::lock_guard lock(m_Shared->Mutex);
            reading = std::move(m_Shared->Reading);
        }
        if (reading.valid())
        {
            reading.wait();
        }
    }

    void ModImports::choose()
    {
        {
            const std::lock_guard lock(m_Shared->Mutex);
            if (!m_Window || m_Shared->Choosing || m_Shared->Reading.valid() || m_Shared->Pending)
            {
                return;
            }
            m_Shared->Choosing = true;
        }
        // Read against the mods and the choices as they are now.
        const std::weak_ptr<Shared> shared = m_Shared;
        const bool shown = m_Window->chooseFile("Import Blackout mods", { { "Blackout packages", "bmod;bpack" } }, [shared, mods = m_Manager.folder(), runtime = m_Manager.runtimeManifest(), preferences = m_Manager.preferences()](std::filesystem::path file)
        {
            const std::shared_ptr<Shared> state = shared.lock();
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
                return PackageImport::prepare(file, mods, runtime, preferences);
            });
        });
        if (!shown)
        {
            const std::lock_guard lock(m_Shared->Mutex);
            m_Shared->Choosing = false;
        }
    }

    std::optional<std::string> ModImports::poll()
    {
        std::optional<std::string> message;
        std::future<std::unique_ptr<PackageImport>> reading;
        {
            const std::lock_guard lock(m_Shared->Mutex);
            if (!m_Shared->Message.empty())
            {
                message = std::exchange(m_Shared->Message, {});
            }
            if (!m_Shared->Reading.valid() || m_Shared->Reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                return message;
            }
            reading = std::move(m_Shared->Reading);
        }
        try
        {
            const std::uint32_t count = offer(reading.get());
            message = count != 0 ? std::format("{} imported", count) : std::string();
        }
        catch (const std::exception& failure)
        {
            Logger::warn("mods: import failed: {}", failure.what());
            message = failure.what();
        }
        return message;
    }

    std::vector<std::string> ModImports::preview() const
    {
        const std::lock_guard lock(m_Shared->Mutex);
        return m_Shared->Pending ? m_Shared->Pending->summary() : std::vector<std::string>();
    }

    std::string ModImports::finish(bool accept)
    {
        std::unique_ptr<PackageImport> package;
        {
            const std::lock_guard lock(m_Shared->Mutex);
            package = std::move(m_Shared->Pending);
        }
        if (!package || !accept)
        {
            return {};
        }
        try
        {
            return std::format("{} imported", commit(*package));
        }
        catch (const std::exception& failure)
        {
            Logger::warn("mods: import failed: {}", failure.what());
            return failure.what();
        }
    }

    std::uint32_t ModImports::offer(std::unique_ptr<PackageImport> package)
    {
        if (package->needsConfirmation())
        {
            const std::lock_guard lock(m_Shared->Mutex);
            if (m_Shared->Pending)
            {
                throw std::runtime_error("Finish the current import first");
            }
            m_Shared->Pending = std::move(package);
            return 0;
        }
        return commit(*package);
    }

    std::uint32_t ModImports::commit(PackageImport& package)
    {
        ModPreferences chosen = m_Manager.preferences();
        const std::uint32_t count = package.commit(chosen);
        if (count != 0)
        {
            m_Manager.installed();
        }
        return count;
    }
}
