#include <foundry/mods/ModDiscovery.hpp>

#include <foundry/mods/ModPreferences.hpp>
#include <foundry/platform/SharedLibrary.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace foundry::mods
{
    namespace
    {
        namespace fs = std::filesystem;

        /// Adds eligible host packages from one level of a directory tree.
        ///
        /// @param root Directory containing package folders.
        /// @param bundled Whether the scanned copies ship with bRunner.
        /// @param runtime Runtime whose identity and superseded packages are excluded.
        /// @param versions Destination grouping all acceptable copies by UUID.
        void Scan(const fs::path& root, bool bundled, const Manifest& runtime, std::map<std::string, std::vector<InstalledMod>>& versions)
        {
            std::error_code error;
            for (fs::directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
            {
                const fs::path folder = entry->path();
                if (!entry->is_directory() || !fs::is_regular_file(folder / "mod.json"))
                {
                    continue;
                }
                std::expected<Manifest, std::string> manifest = Manifest::Read(folder / "mod.json");
                if (!manifest)
                {
                    Logger::Warn("mods: {}: mod.json: {}", folder.string(), manifest.error());
                    continue;
                }
                if (manifest->IsRuntime || manifest->UUID == runtime.UUID || manifest->ID == runtime.ID)
                {
                    continue;
                }
                if (std::ranges::contains(runtime.Supersedes, manifest->UUID))
                {
                    Logger::Info("mods: {} skipped: superseded by runtime", manifest->ID.empty() ? manifest->UUID : manifest->ID);
                    continue;
                }
                const std::optional<std::string> executable = manifest->GetExecutable();
                if (!executable)
                {
                    Logger::Warn("mods: {} {} skipped: no {} build", manifest->Name, manifest->VersionText, platform::SharedLibrary::GetSystemName());
                    continue;
                }
                InstalledMod mod = { std::move(*manifest), folder, folder / *executable, bundled };
                if (!fs::is_regular_file(mod.Library))
                {
                    Logger::Warn("mods: {}: {} missing", folder.string(), mod.Library.filename().string());
                    continue;
                }
                versions[mod.Info.UUID].push_back(std::move(mod));
            }
        }
    }

    std::map<std::string, InstalledMod> ModDiscovery::Find(const fs::path& mods, const Manifest& runtime, const ModPreferences& preferences)
    {
        std::map<std::string, std::vector<InstalledMod>> versions;
        Scan(mods / "bundled", true, runtime, versions);
        Scan(mods, false, runtime, versions);
        std::map<std::string, InstalledMod> selected;
        std::map<std::string, std::string> byID;
        for (auto& [uuid, copies] : versions)
        {
            const std::string* pin = preferences.PinnedVersion(uuid);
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
                Logger::Warn("mods: {} skipped: copies disagree on ID", uuid);
                continue;
            }
            if (!chosen.Info.ID.empty())
            {
                if (const auto [owner, added] = byID.try_emplace(chosen.Info.ID, uuid); !added)
                {
                    Logger::Warn("mods: {} and {} share ID {}; {} skipped", owner->second, uuid, chosen.Info.ID, uuid);
                    continue;
                }
            }
            Logger::Info("mods: found {} {} at {}{}{}", chosen.Info.Name, chosen.Info.VersionText, chosen.Directory.lexically_relative(mods).generic_string(),
                         copies.size() > 1 ? std::format(", {} copies", copies.size()) : std::string(), pin && chosen.Info.VersionText == *pin ? ", pinned" : "");
            selected.emplace(uuid, std::move(chosen));
        }
        return selected;
    }
}
