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
    ModPreferences importPreferences();
    unsigned commitImport(PackageImport& package);
    bool start(const blackout::RuntimeHost*, const char* directory, const char* ownDirectory);
    const blackout::RuntimeHost& host();
    const std::filesystem::path& modsDirectory();

    struct StorageIdentity
    {
        std::string_view Name, UUID;
    };

    StorageIdentity storageIdentity(const blackout::ModAPI* owner);
    void tick(bool gameplay, bool focused, int level);
    void shutdown();
    std::vector<ModInfo> list();
    bool pendingActivationChanges();
    bool setEnabled(const std::string& id, bool enabled);
}
