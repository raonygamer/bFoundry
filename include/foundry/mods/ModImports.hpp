#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/PackageImport.hpp>

#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace runner::platform
{
    class Window;
}

namespace foundry::mods
{
    class ModManager;

    // Packages the player imports while the title runs: chosen in the system's file dialog,
    // read on a thread of their own, then installed beside the mods, or, where they replace
    // mods or are a .bpack, kept for the player to read and accept first. On the title's
    // thread but where said.
    class FOUNDRY_API ModImports
    {
    public:
        // dialogWindow shows the dialog; none where there is no window. modManager must outlive the
        // imports.
        ModImports(ModManager& modManager, runner::platform::Window* dialogWindow);
        ~ModImports();
        ModImports(const ModImports&) = delete;
        ModImports& operator=(const ModImports&) = delete;

        // Shows the file dialog, unless a package is being read or waits for the player.
        void Choose();

        // A line for the player where the import moved on since: that the package is being
        // read, how many mods were installed, or why it failed.
        std::optional<std::string> Poll();

        // What the package waiting for the player does, a line each; empty where none waits.
        std::vector<std::string> GetPreview() const;

        // Installs the package waiting, where accept, or drops it: a line for the player.
        std::string Finish(bool accept);

    private:
        // What the dialog's callback, on any thread, shares with the imports, which may be
        // gone by then.
        struct Shared
        {
            std::mutex Mutex;
            std::future<std::unique_ptr<PackageImport>> Reading;
            std::unique_ptr<PackageImport> Pending;
            std::string Message;
            bool Choosing = false;
        };

        // Installs package, or keeps it for the player where it needs confirming: how many
        // mods were installed.
        std::uint32_t Offer(std::unique_ptr<PackageImport> package);
        std::uint32_t Commit(PackageImport& package);

        ModManager& manager;
        runner::platform::Window* window;
        std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    };
}
