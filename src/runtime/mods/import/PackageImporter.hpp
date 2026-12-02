#pragma once
#include "runtime/mods/lifecycle/ModPreferences.hpp"
#include "runtime/mods/manifest/ModDiscovery.hpp"
#include <memory>
#include <vector>

namespace mods
{
    class PackageImport
    {
    public:
        static std::unique_ptr<PackageImport> prepare(const std::filesystem::path& file, const std::filesystem::path& root, const ModPreferences& preferences);
        ~PackageImport();
        PackageImport(const PackageImport&) = delete;
        PackageImport& operator=(const PackageImport&) = delete;
        unsigned commit(ModPreferences& preferences);

        bool needsConfirmation() const
        {
            return m_Replace;
        }

        const std::vector<std::string>& summary() const
        {
            return m_Summary;
        }

    private:
        explicit PackageImport(const std::filesystem::path& root);
        void stage(const std::filesystem::path& archive);
        void compare(const ModPreferences& preferences);

        struct Item
        {
            Manifest Info;
            std::filesystem::path Staged, Target;
        };

        std::filesystem::path m_Root, m_Stage;
        std::vector<Item> m_Items;
        std::vector<std::string> m_Summary;
        ModDiscovery::Packages m_Current;
        ModPreferences::Versions m_Pins;
        std::set<std::string> m_Disable, m_UUIDs, m_IDs;
        std::uint64_t m_Remaining = 16ull << 30;
        bool m_Replace{}, m_Committed{};
    };

    std::filesystem::path choosePackage();
}
