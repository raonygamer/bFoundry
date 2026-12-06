#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/PackageImport.hpp>

#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace brunner::platform
{
    class Window;
}

namespace blackout::mods
{
    class ModManager;

    // Packages the player imports while the title runs: chosen in the system's file dialog,
    // read on a thread of their own, then installed beside the mods, or, where they replace
    // mods or are a .bpack, kept for the player to read and accept first. On the title's
    // thread but where said.
    class BLACKOUT_API ModImports
    {
    public:
        // window shows the dialog; none where there is no window. manager must outlive the
        // imports.
        ModImports(ModManager& manager, brunner::platform::Window* window);
        ~ModImports();
        ModImports(const ModImports&) = delete;
        ModImports& operator=(const ModImports&) = delete;

        // Shows the file dialog, unless a package is being read or waits for the player.
        void choose();

        // A line for the player where the import moved on since: that the package is being
        // read, how many mods were installed, or why it failed.
        std::optional<std::string> poll();

        // What the package waiting for the player does, a line each; empty where none waits.
        std::vector<std::string> preview() const;

        // Installs the package waiting, where accept, or drops it: a line for the player.
        std::string finish(bool accept);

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
        std::uint32_t offer(std::unique_ptr<PackageImport> package);
        std::uint32_t commit(PackageImport& package);

        ModManager& m_Manager;
        brunner::platform::Window* m_Window;
        std::shared_ptr<Shared> m_Shared = std::make_shared<Shared>();
    };
}
