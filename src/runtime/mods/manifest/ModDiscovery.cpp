#include "runtime/mods/manifest/ModDiscovery.hpp"
#include <algorithm>
#include <optional>

namespace mods
{
    namespace fs = std::filesystem;

    ModDiscovery::Packages ModDiscovery::scan(const fs::path& root, Report report, const Versions& pins, const fs::path& reserved, const fs::path& runtime, const Manifest* self)
    {
        Packages packages;
        std::error_code ec;
        fs::directory_iterator directory(root, ec);
        std::map<std::string, std::vector<InstalledMod>> versions;
        for (const auto end = fs::directory_iterator(); directory != end; directory.increment(ec))
        {
            const auto dir = directory->path();
            try
            {
                if (dir == reserved || !fs::is_regular_file(dir / "mod.json"))
                    continue;
                auto manifest = readManifest(dir / "mod.json");
                if (self && dir != runtime && (manifest.IsRuntime || manifest.UUID == self->UUID || manifest.ID == self->ID))
                {
                    report(dir, "Skipped package because a runtime is already selected");
                    continue;
                }
                if (self && std::ranges::find(self->Supersedes, manifest.UUID) != self->Supersedes.end())
                {
                    report(dir, "Package superseded by the active runtime");
                    continue;
                }
                auto& group = versions[manifest.UUID];
                group.push_back({ std::move(manifest), dir, fs::is_regular_file(dir / "mod.dll") ? "" : "Missing mod.dll" });
            }
            catch (const std::exception& error)
            {
                report(dir, error.what());
            }
        }
        if (ec && ec != std::errc::no_such_file_or_directory)
            report(root, ec.message());
        for (auto& [uuid, group] : versions)
        {
            // A usable DLL takes precedence over an incomplete installation. Resolve equal
            // versions deterministically and expose genuinely ambiguous installations as errors.
            const auto pin = pins.find(uuid);
            auto preferredVersion = [&](const InstalledMod& item)
            {
                return pin != pins.end() && item.Info.VersionText == pin->second;
            };
            std::ranges::sort(group, [&](const InstalledMod& a, const InstalledMod& b)
            {
                if (a.Error.empty() != b.Error.empty())
                    return a.Error.empty();
                if (preferredVersion(a) != preferredVersion(b))
                    return preferredVersion(a);
                if (a.Info.Version != b.Info.Version)
                    return a.Info.Version > b.Info.Version;
                return a.Directory < b.Directory;
            });
            auto& preferred = group.front();
            preferred.Info.AlwaysActive |= std::ranges::any_of(group, [&](const InstalledMod& version)
            {
                return version.Error.empty() && version.Info.ID == preferred.Info.ID && version.Info.AlwaysActive;
            });
            if (std::ranges::any_of(group, [&](const InstalledMod& other)
            {
                return other.Info.ID != preferred.Info.ID;
            }))
                preferred.Error = "Conflicting IDs for the same UUID";
            else if (group.size() > 1 && group[1].Error.empty() && group[1].Info.Version == preferred.Info.Version)
                preferred.Error = "Duplicate UUID and version";
            if (!preferred.Error.empty())
                report(preferred.Directory, preferred.Error);
            packages.emplace(uuid, std::move(preferred));
        }
        return packages;
    }

    ModDiscovery::Packages ModDiscovery::discover(const fs::path& bundled, const fs::path& user, Report report, const Versions& pins, const fs::path& runtime)
    {
        const auto self = runtime.empty() ? std::optional<Manifest>{} : std::optional{ readManifest(runtime / "mod.json") };
        auto selected = scan(bundled, report, pins, {}, runtime, self ? &*self : nullptr);
        for (auto& [uuid, package] : selected) package.Baseline = true;
        std::map<std::string, std::string> bundledIDs;
        for (const auto& [uuid, package] : selected)
            if (!package.Info.ID.empty())
                bundledIDs.emplace(package.Info.ID, uuid);
        for (auto& [uuid, update] : scan(user, report, pins, bundled, runtime, self ? &*self : nullptr))
        {
            auto owner = bundledIDs.find(update.Info.ID);
            if (owner != bundledIDs.end() && owner->second != uuid)
            {
                report(update.Directory, "Override UUID differs from bundled mod with the same ID");
                continue;
            }
            auto [it, inserted] = selected.try_emplace(uuid);
            auto& installed = it->second;
            if (!inserted)
            {
                if (installed.Info.ID != update.Info.ID)
                {
                    report(update.Directory, "Override ID differs from bundled mod with the same UUID");
                    continue;
                }
                if (!update.Error.empty())
                {
                    report(update.Directory, update.Error);
                    continue;
                }
                const auto pin = pins.find(uuid);
                const bool useUpdate = pin != pins.end() && update.Info.VersionText == pin->second;
                const bool useBundle = pin != pins.end() && installed.Info.VersionText == pin->second;
                if (installed.Error.empty() && (useBundle || (!useUpdate && update.Info.Version <= installed.Info.Version)))
                    continue;
                update.Info.AlwaysActive |= installed.Info.AlwaysActive;
                update.Baseline = installed.Baseline;
            }
            installed = std::move(update);
        }
        return selected;
    }
}
