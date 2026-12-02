#include "ModManagement.hpp"
#include "ModEntryView.hpp"

#include "runtime/mods/import/PackageImporter.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <atomic>
#include <future>
#include <mutex>

namespace mods
{
    namespace
    {
        std::atomic<bool> s_Imported{};
        std::mutex s_Mutex;
        std::future<std::unique_ptr<PackageImport>> s_Reading;
        std::unique_ptr<PackageImport> s_Pending;
        std::string s_Message;

        unsigned offer(std::unique_ptr<PackageImport> package)
        {
            if (package->needsConfirmation())
            {
                std::lock_guard lock(s_Mutex);
                if (s_Pending)
                    throw std::runtime_error("Finish the current import first");
                s_Pending = std::move(package);
                return 0;
            }
            auto count = commitImport(*package);
            if (count)
                s_Imported = true;
            return count;
        }

        unsigned import(const char* file, void* context, blackout::MenuLineWriter error)
        {
            try
            {
                const auto path = file ? std::filesystem::u8path(file) : choosePackage();
                if (path.empty())
                    return 0;
                return offer(PackageImport::prepare(path, modsDirectory(), importPreferences()));
            }
            catch (const std::exception& failure)
            {
                host().Log(failure.what());
                if (error)
                    error(context, failure.what());
                return 0;
            }
        }
    }

    void ModManagement::chooseImport()
    {
        const auto preferences = importPreferences();
        {
            std::lock_guard lock(s_Mutex);
            if (s_Reading.valid() || s_Pending)
                return;
        }
        const auto path = choosePackage();
        if (path.empty())
            return;
        std::lock_guard lock(s_Mutex);
        if (s_Reading.valid() || s_Pending)
            return;
        s_Message = "Reading package...";
        s_Reading = std::async(std::launch::async, [path, preferences]
        {
            return PackageImport::prepare(path, modsDirectory(), preferences);
        });
    }

    bool ModManagement::pollImport(std::string& message)
    {
        bool changed = false;
        std::future<std::unique_ptr<PackageImport>> job;
        {
            std::lock_guard lock(s_Mutex);
            if (!s_Message.empty())
            {
                message = std::exchange(s_Message, {});
                changed = true;
            }
            if (!s_Reading.valid() || s_Reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return changed;
            job = std::move(s_Reading);
        }
        try
        {
            auto count = offer(job.get());
            message = count ? std::to_string(count) + " imported" : "";
        }
        catch (const std::exception& failure)
        {
            message = failure.what();
        }
        return true;
    }

    std::vector<std::string> ModManagement::preview()
    {
        std::lock_guard lock(s_Mutex);
        return s_Pending ? s_Pending->summary() : std::vector<std::string>{};
    }

    void ModManagement::finishImport(bool accept, std::string& message)
    {
        std::unique_ptr<PackageImport> package;
        {
            std::lock_guard lock(s_Mutex);
            package = std::move(s_Pending);
        }
        if (!package || !accept)
            return;
        try
        {
            const auto count = commitImport(*package);
            if (count)
                s_Imported = true;
            message = std::to_string(count) + " imported";
        }
        catch (const std::exception& failure)
        {
            message = failure.what();
        }
    }

    const blackout::ModImport& ModManagement::imports()
    {
        static constexpr blackout::ModImport s_Service{
            [](void* context, blackout::MenuLineWriter write)
        {
            try
            {
                chooseImport();
            }
            catch (const std::exception& e)
            {
                if (write)
                    write(context, e.what());
            }
        },
            [](void* context, blackout::MenuLineWriter write)
        {
            std::string message;
            if (pollImport(message) && write)
                write(context, message.c_str());
        },
            [](void* context, blackout::MenuLineWriter write)
        {
            if (write)
                for (const auto& line : preview()) write(context, line.c_str());
        },
            [](bool accepted, void* context, blackout::MenuLineWriter write)
        {
            std::string message;
            finishImport(accepted, message);
            if (write)
                write(context, message.c_str());
        }
        };
        return s_Service;
    }

    const blackout::ModsMenu& ModManagement::service()
    {
        static constexpr blackout::ModsMenu s_Menu{
            [](void* context, blackout::ModVisitor visit)
        {
            if (visit)
                for (const auto& mod : list()) visit(context, ModEntryView(mod).Entry);
        },
            [](const char* uuid, bool enabled)
        {
            return uuid && setEnabled(uuid, enabled);
        },
            import, []
        {
            return s_Imported.load() || pendingActivationChanges();
        }, []
        {
            return host().Restart();
        }
        };
        return s_Menu;
    }
}
