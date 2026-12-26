#include <foundry/ui/mods/ModCatalog.hpp>

#include <foundry/mods/ModManager.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace foundry::ui::mods
{
    namespace
    {
        /// Keeps the package's library credits separate from resolved mod requirements.
        ///
        /// @param directory Root of this installed version.
        /// @param requirements Mod names and version ranges resolved by the manager.
        /// @return Paragraphs for the dependency area of the card.
        std::vector<std::string> DescribeDependencies(const runner::package::Path& directory, std::vector<std::string> requirements = {})
        {
            for (auto& requirement : requirements)
                requirement.insert(0, "Requires ");
            const auto labels = foundry::mods::Manifest::ReadDeclaredDependencies(directory / "mod.json");
            if (!labels.empty())
            {
                auto& libraries = requirements.emplace_back("Libraries   ");
                for (std::size_t index = 0; index < labels.size(); ++index)
                {
                    if (index != 0)
                        libraries += ", ";
                    libraries += labels[index];
                }
            }
            return requirements;
        }
    }

    void ModCatalog::Refresh(const foundry::mods::ModManager& manager, std::string_view runtimeUpdate)
    {
        entries.clear();
        tab = ModTab::Installed;
        message.clear();
        const foundry::mods::Manifest& runtime = manager.GetRuntimeManifest();
        entries.push_back({
            .UUID = runtime.UUID,
            .Name = runtime.Name,
            .Status = "Runtime",
            .Source = manager.IsRuntimeBundled() ? "Bundled" : "Mod folder",
            .Version = runtime.VersionText,
            .Author = runtime.Author,
            .ID = runtime.ID,
            .Description = runtime.Description,
            .Blocker = {},
            .Dependencies = {},
            .Enabled = true,
            .AlwaysActive = true,
            .Runtime = true,
        });
        if (runtimeUpdate.empty())
        {
            entries.front().Dependencies = DescribeDependencies(manager.GetRuntimeDirectory());
        }
        else
        {
            auto& entry = entries.front();
            entry.Version = runtimeUpdate;
            entry.Status = "Running " + runtime.VersionText + "   /   Restart to update";
            entry.Source = "Mod folder";
        }
        for (foundry::mods::ModEntry& mod : manager.GetEntries())
        {
            const foundry::mods::Manifest& info = mod.Package.Info;
            auto dependencies = DescribeDependencies(mod.Package.Directory, std::move(mod.Dependencies));
            entries.push_back({ info.UUID, info.Name, std::move(mod.Status), mod.Package.Bundled ? "Bundled" : "Mod folder", info.VersionText, info.Author, info.ID, info.Description, std::move(mod.Blocker), std::move(dependencies), mod.Enabled, info.AlwaysActive, !mod.Reloadable });
        }
    }

    void ModCatalog::Select(ModTab page, std::span<const foundry::mods::ModRelease> releases, std::string status)
    {
        tab = page;
        if (tab == ModTab::Installed)
            return;
        const auto installed = std::exchange(entries, {});
        message = std::move(status);
        if (!message.empty())
            return;
        for (const auto& release : releases)
        {
            if (!release.Details)
                continue;
            const auto previous = std::ranges::find(installed, release.UUID, &ModListing::UUID);
            const bool present = previous != installed.end();
            const auto latest = foundry::mods::ModVersion::Parse(release.Version);
            const bool upgrade = present && latest && foundry::mods::ModVersion::Parse(previous->Version) < latest;
            if (tab == ModTab::Updates && (!upgrade || !release.Details->Active.Compatible))
                continue;
            ModListing entry;
            entry.UUID = release.UUID;
            entry.Profile = release.ID;
            entry.Name = release.Name;
            entry.Source = "mod.io";
            entry.Author = release.Author;
            entry.Version = release.Version;
            entry.Description = release.Summary;
            entry.Bytes = release.Size;
            entry.Details = release.Details;
            if (present && previous->Version == release.Version)
                entry.Dependencies = previous->Dependencies;
            entry.Available = (!present || upgrade) && entry.Details->Active.Compatible;
            if (!entry.Details->Active.Compatible)
                entry.Status = "Unavailable on this platform";
            else if (upgrade)
                entry.Status = "Installed  " + previous->Version;
            else
                entry.Status = present ? "Installed" : "Available";
            entry.Enabled = present;
            entries.push_back(std::move(entry));
        }
        if (entries.empty())
            message = tab == ModTab::Updates ? "No updates available" : "No releases available";
    }

    std::vector<ModDetail> ModCatalog::Files(const foundry::mods::ModHistory& history, std::uint64_t active)
    {
        using enum ModDetail::Kind;
        std::vector<ModDetail> lines;
        if (!history.Error.empty())
            return { { "Could not load files", Notice }, { history.Error } };
        if (history.Files.empty())
            return { { "No published files" } };
        for (const auto& file : history.Files)
        {
            if (!lines.empty())
                lines.emplace_back();
            auto title = file.Version.empty() ? std::format("File {}", file.ID) : file.Version;
            if (file.ID == active)
                title += "   /   Current";
            lines.push_back({ std::move(title), Heading });
            const auto date = file.Date.empty() ? std::string() : file.Date + "   /   ";
            lines.push_back({ std::format("{}{:.2f} MB   {}", date, static_cast<double>(file.Size) / 1000000.0, file.Name) });
            lines.push_back({ file.Platforms.empty() ? "Platforms not listed" : file.Platforms, Source });
        }
        return lines;
    }

    std::vector<ModDetail> ModCatalog::Details(std::size_t index) const
    {
        if (index >= entries.size())
        {
            return {};
        }
        using enum ModDetail::Kind;
        const ModListing& entry = entries[index];
        std::vector<ModDetail> lines;
        if (entry.Details)
        {
            const auto& active = entry.Details->Active;
            auto size = std::format("{:.2f} MB", static_cast<double>(active.Size) / 1000000.0);
            if (!active.Date.empty())
                size += "   /   " + active.Date;
            lines.push_back({ std::move(size), Source });
            lines.push_back({ active.Platforms.empty() ? "Platforms not listed" : "Platforms   " + active.Platforms, active.Compatible ? Body : Notice });
            lines.emplace_back();
            lines.push_back({ entry.Details->Description.empty() ? entry.Description : entry.Details->Description });
        }
        else if (!entry.Description.empty())
            lines.push_back({ entry.Description });
        if ((entry.RequiresRestart && !entry.AlwaysActive) || !entry.Blocker.empty() || !entry.Dependencies.empty())
        {
            lines.emplace_back();
        }
        if (entry.RequiresRestart && entry.CanToggle() && !entry.Status.starts_with("Restart"))
        {
            lines.push_back({ "Restart required after changes", Notice });
        }
        if (!entry.Blocker.empty())
        {
            lines.push_back({ "In use by " + entry.Blocker, Notice });
        }
        for (const std::string& dependency : entry.Dependencies)
        {
            lines.push_back({ dependency });
        }
        return lines;
    }
}
