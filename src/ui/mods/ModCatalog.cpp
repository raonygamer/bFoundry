#include <foundry/ui/mods/ModCatalog.hpp>

#include <foundry/mods/ModManager.hpp>

#include <sstream>

namespace foundry::ui::mods
{
    namespace
    {
        /// Target line width in bytes, allowing a longer unbroken word.
        constexpr std::size_t LineWidth = 36;
    }

    void ModCatalog::Refresh(const foundry::mods::ModManager& manager)
    {
        entries.clear();
        const foundry::mods::Manifest& runtime = manager.GetRuntimeManifest();
        entries.push_back({
            .UUID = runtime.UUID,
            .Name = runtime.Name,
            .Status = "Runs the mods",
            .Source = "Bundled",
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

    std::vector<std::string> ModCatalog::Details(std::size_t index) const
    {
        std::vector<std::string> lines;
        if (index >= entries.size())
        {
            return lines;
        }
        const ModListing& entry = entries[index];
        const auto append = [&lines](const std::string& text)
        {
            std::istringstream words(text);
            std::string line;
            for (std::string word; words >> word;)
            {
                if (!line.empty() && line.size() + 1 + word.size() > LineWidth)
                {
                    lines.push_back(std::move(line));
                    line.clear();
                }
                if (!line.empty())
                {
                    line += ' ';
                }
                line += word;
            }
            if (!line.empty())
            {
                lines.push_back(std::move(line));
            }
        };
        append(entry.Name);
        append(entry.Status);
        append(entry.Source);
        append("Version " + entry.Version + "  /  " + entry.Author);
        if (!entry.ID.empty())
        {
            append(entry.ID);
        }
        lines.emplace_back();
        append(entry.Description);
        lines.emplace_back();
        if (entry.RequiresRestart && !entry.AlwaysActive)
        {
            append("Changes require a restart");
        }
        if (!entry.Blocker.empty())
        {
            append("In use by " + entry.Blocker);
        }
        for (const std::string& dependency : entry.Dependencies)
        {
            append(dependency);
        }
        return lines;
    }
}
