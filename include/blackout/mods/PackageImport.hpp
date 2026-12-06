#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/ModDiscovery.hpp>
#include <blackout/mods/ModPreferences.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace blackout::mods
{
    // Mods imported from a package: a .bmod, a ZIP archive of one mod's package, mod.json
    // and its library for this system among its files, or a .bpack, a ZIP archive of
    // .bmods. Read into a folder of its own in the mods folder, then, once accepted,
    // installed beside the mods as uuid@version, the user's choices kept: an update or a
    // downgrade pins the version where the user had pinned one, or where it is older, and
    // mods that could no longer load are turned off. Throws std::runtime_error, with a line
    // for the player, where it cannot. Its folder goes as it is destroyed.
    class BLACKOUT_API PackageImport
    {
    public:
        // Reads file into a folder in mods, checked against the mods installed beside
        // runtime and the choices in preferences. Any thread.
        static std::unique_ptr<PackageImport> prepare(const std::filesystem::path& file, const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences);

        ~PackageImport();
        PackageImport(const PackageImport&) = delete;
        PackageImport& operator=(const PackageImport&) = delete;

        // Whether it replaces mods installed, or is a .bpack, which the player confirms
        // after reading summary first.
        bool needsConfirmation() const noexcept
        {
            return m_Confirm;
        }

        // What it does, a line each.
        const std::vector<std::string>& summary() const noexcept
        {
            return m_Summary;
        }

        // Installs the mods, and keeps the choices in preferences, where neither the mods
        // installed nor the choices changed since it was read: how many it installed.
        std::uint32_t commit(ModPreferences& preferences);

    private:
        struct Item
        {
            Manifest Info;
            // Where it was read to; empty for a version already installed.
            std::filesystem::path Staged;
            std::filesystem::path Target;
        };

        PackageImport(const std::filesystem::path& mods, const Manifest& runtime);
        void stage(const std::filesystem::path& archive);
        void compare(const ModPreferences& preferences);

        std::filesystem::path m_Mods;
        std::filesystem::path m_Stage;
        Manifest m_Runtime;
        std::vector<Item> m_Items;
        std::vector<std::string> m_Summary;
        std::map<std::string, InstalledMod> m_Current;
        ModPreferences m_Chosen;
        std::set<std::string> m_UUIDs;
        std::set<std::string> m_IDs;
        // What its files may take, in all.
        std::uint64_t m_Remaining = 16ull << 30;
        bool m_Confirm = false;
        bool m_Committed = false;
    };
}
