#include <foundry/ui/mods/ModCatalog.hpp>

#include <foundry/mods/ModManager.hpp>

#include <utility>

namespace foundry::ui::mods
{
    void ModCatalog::Refresh(const foundry::mods::ModManager& manager)
    {
        entries.clear();
        const foundry::mods::Manifest& runtime = manager.GetRuntimeManifest();
        entries.push_back({
            .UUID = runtime.UUID,
            .Name = runtime.Name,
            .Status = "Runs the mods",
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
        for (foundry::mods::ModEntry& mod : manager.GetEntries())
        {
            const foundry::mods::Manifest& info = mod.Package.Info;
            entries.push_back({ info.UUID, info.Name, std::move(mod.Status), mod.Package.Bundled ? "Bundled" : "Mod folder", info.VersionText, info.Author, info.ID, info.Description, std::move(mod.Blocker), std::move(mod.Dependencies), mod.Enabled, info.AlwaysActive, !mod.Reloadable });
        }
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
            { entry.Name, Heading },
            { entry.Status },
            { entry.Source, Source },
            { "Version " + entry.Version + "  /  " + entry.Author },
        };
        if (!entry.ID.empty())
        {
            lines.push_back({ entry.ID });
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
        if (entry.RequiresRestart && !entry.AlwaysActive)
        {
            lines.push_back({ "Changes require a restart", Notice });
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
