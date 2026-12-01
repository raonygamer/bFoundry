#pragma once
#include "runtime/mods/manifest/Manifest.hpp"
#include <map>

namespace mods
{
    struct InstalledMod
    {
        Manifest Info;
        std::filesystem::path Directory;
        std::string Error;
        bool Baseline = false;
    };

    class ModDiscovery
    {
    public:
        using Versions = std::map<std::string, std::string>;
        using Packages = std::map<std::string, InstalledMod>;
        using Report = void (*)(const std::filesystem::path&, const std::string&);
        static Packages discover(const std::filesystem::path& bundled, const std::filesystem::path& user, Report report, const Versions& versions = {}, const std::filesystem::path& runtime = {});

    private:
        static Packages scan(const std::filesystem::path& root, Report report, const Versions& versions, const std::filesystem::path& reserved, const std::filesystem::path& runtime, const Manifest* self);
    };
}
