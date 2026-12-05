#include <blackout/mods/ModDiscovery.hpp>

#include <blackout/mods/ModPreferences.hpp>
#include <blackout/platform/SharedLibrary.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace blackout::mods
{
    namespace
    {
        namespace fs = std::filesystem;

        void scan(const fs::path& root, bool bundled, const Manifest& runtime, std::map<std::string, std::vector<InstalledMod>>& versions)
        {
            std::error_code error;
            for (fs::directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
            {
                const fs::path folder = entry->path();
                if (!entry->is_directory() || !fs::is_regular_file(folder / "mod.json"))
                {
                    continue;
                }
                std::expected<Manifest, std::string> manifest = Manifest::read(folder / "mod.json");
                if (!manifest)
                {
                    Logger::warn("the mod in {}: its mod.json {}", folder.string(), manifest.error());
                    continue;
                }
                if (manifest->IsRuntime || manifest->UUID == runtime.UUID || manifest->ID == runtime.ID)
                {
                    continue;
                }
                if (std::ranges::contains(runtime.Supersedes, manifest->UUID))
                {
                    Logger::info("the mod {} is part of the runtime now", manifest->ID.empty() ? manifest->UUID : manifest->ID);
                    continue;
                }
                if (!manifest->runsHere())
                {
                    Logger::warn("the mod {} {} is not built for {}", manifest->Name, manifest->VersionText, platform::SharedLibrary::systemName());
                    continue;
                }
                // Its library is named after its id, as what other mods link against.
                const std::string library = platform::SharedLibrary::fileName(manifest->ID);
                InstalledMod mod = { std::move(*manifest), folder, folder / library, bundled };
                if (!fs::is_regular_file(mod.Library))
                {
                    Logger::warn("the mod in {} has no {}", folder.string(), mod.Library.filename().string());
                    continue;
                }
                versions[mod.Info.UUID].push_back(std::move(mod));
            }
        }
    }

    std::map<std::string, InstalledMod> ModDiscovery::find(const fs::path& mods, const Manifest& runtime, const ModPreferences& preferences)
    {
        std::map<std::string, std::vector<InstalledMod>> versions;
        scan(mods / "bundled", true, runtime, versions);
        scan(mods, false, runtime, versions);
        std::map<std::string, InstalledMod> selected;
        std::map<std::string, std::string> byID;
        for (auto& [uuid, copies] : versions)
        {
            const std::string* pin = preferences.pinnedVersion(uuid);
            std::ranges::sort(copies, [pin](const InstalledMod& a, const InstalledMod& b)
            {
                const bool aPinned = pin && a.Info.VersionText == *pin;
                const bool bPinned = pin && b.Info.VersionText == *pin;
                if (aPinned != bPinned)
                {
                    return aPinned;
                }
                if (a.Info.Version != b.Info.Version)
                {
                    return a.Info.Version > b.Info.Version;
                }
                if (a.Bundled != b.Bundled)
                {
                    return !a.Bundled;
                }
                return a.Directory < b.Directory;
            });
            InstalledMod& chosen = copies.front();
            if (std::ranges::any_of(copies, [&chosen](const InstalledMod& copy)
            {
                return copy.Info.ID != chosen.Info.ID;
            }))
            {
                Logger::warn("the copies of the mod {} disagree on its ID; none is loaded", uuid);
                continue;
            }
            if (!chosen.Info.ID.empty())
            {
                if (const auto [owner, added] = byID.try_emplace(chosen.Info.ID, uuid); !added)
                {
                    Logger::warn("the mods {} and {} are both named {}; {} is not loaded", owner->second, uuid, chosen.Info.ID, uuid);
                    continue;
                }
            }
            selected.emplace(uuid, std::move(chosen));
        }
        return selected;
    }
}
