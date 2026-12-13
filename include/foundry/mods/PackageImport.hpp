#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace foundry::mods
{
    // Mods imported from a package: a .bmod, a ZIP archive of one mod's package, mod.json
    // and its library for this system among its files, or a .bpack, a ZIP archive of
    // .bmods. Read into a folder of its own in the mods folder, then, once accepted,
    // installed beside the mods as uuid@version, the user's choices kept: an update or a
    // downgrade pins the version where the user had pinned one, or where it is older, and
    // mods that could no longer load are turned off. Throws std::runtime_error, with a line
    // for the player, where it cannot. Its folder goes as it is destroyed.
    class FOUNDRY_API PackageImport
    {
    public:
        // Reads file into a folder in mods, checked against the mods installed beside
        // runtime and the choices in preferences. Any thread.
        static std::unique_ptr<PackageImport> Prepare(const std::filesystem::path& file, const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences);

        ~PackageImport();
        PackageImport(const PackageImport&) = delete;
        PackageImport& operator=(const PackageImport&) = delete;

        // Whether it replaces mods installed, or is a .bpack, which the player confirms
        // after reading summary first.
        bool NeedsConfirmation() const noexcept
        {
            return confirm;
        }

        // What it does, a line each.
        const std::vector<std::string>& GetSummary() const noexcept
        {
            return summary;
        }

        // Installs the mods, and keeps the choices in preferences, where neither the mods
        // installed nor the choices changed since it was read: how many it installed.
        std::uint32_t Commit(ModPreferences& preferences);

    private:
        struct Item
        {
            Manifest Info;
            // Where it was read to; empty for a version already installed.
            std::filesystem::path Staged;
            std::filesystem::path Target;
        };

        PackageImport(const std::filesystem::path& modsFolder, const Manifest& ownManifest);
        void Stage(const std::filesystem::path& archive);
        void Compare(const ModPreferences& preferences);

        std::filesystem::path mods;
        std::filesystem::path stage;
        Manifest runtime;
        std::vector<Item> items;
        std::vector<std::string> summary;
        std::map<std::string, InstalledMod> current;
        ModPreferences chosen;
        std::set<std::string> uuids;
        std::set<std::string> ids;
        // What its files may take, in all.
        std::uint64_t remaining = 16ull << 30;
        bool confirm = false;
        bool committed = false;
    };
}
