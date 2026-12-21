#include <foundry/ui/mods/ModCatalog.hpp>

#include <foundry/mods/ModManager.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace foundry::ui::mods
{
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
        if (!runtimeUpdate.empty())
        {
            auto& entry = entries.front();
            entry.Version = runtimeUpdate;
            entry.Status = "Running " + runtime.VersionText + "   /   Restart to update";
            entry.Source = "Mod folder";
        }
        for (foundry::mods::ModEntry& mod : manager.GetEntries())
        {
            const foundry::mods::Manifest& info = mod.Package.Info;
            entries.push_back({ info.UUID, info.Name, std::move(mod.Status), mod.Package.Bundled ? "Bundled" : "Mod folder", info.VersionText, info.Author, info.ID, info.Description, std::move(mod.Blocker), std::move(mod.Dependencies), mod.Enabled, info.AlwaysActive, !mod.Reloadable });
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
            entry.Available = (!present || upgrade) && entry.Details->Active.Compatible;
            if (!entry.Details->Active.Compatible)
                entry.Status = "Unavailable on this platform";
            else if (upgrade)
                entry.Status = previous->Version + " > " + release.Version;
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
        std::vector<ModDetail> lines = {
            { entry.Author.empty() ? entry.Source : entry.Author + "   /   " + entry.Source, Source },
            { entry.Status, Heading },
        };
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
            return lines;
        }
        if (!entry.Description.empty())
        {
            lines.emplace_back();
            lines.push_back({ entry.Description });
        }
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
            lines.push_back({ "Requires " + dependency });
        }
        return lines;
    }
}
