#pragma once
#include <blackout/Runtime.hpp>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
namespace mods
{
    struct ModInfo
    {
        std::string UUID, Name, Version, Author, Description, Status, Activation;
        bool Enabled;
        std::string ID;
        std::vector<std::string> Dependencies;
        std::string DisableBlocker;
        bool Bundled = false;
        bool AlwaysActive = false;
        bool RequiresRestart = false;
        bool PendingRestart = false;
    };
    class PackageImport;
    class ModPreferences;
    ModPreferences ImportPreferences();
    unsigned CommitImport(PackageImport& package);
    bool Start(const blackout::RuntimeHost*, const char* directory, const char* ownDirectory);
    const blackout::RuntimeHost& Host();
    const std::filesystem::path& ModsDirectory();
    void Tick(bool gameplay, bool focused, int level);
    void Shutdown();
    std::vector<ModInfo> List();
    bool PendingActivationChanges();
    bool SetEnabled(const std::string& id, bool enabled);
}
