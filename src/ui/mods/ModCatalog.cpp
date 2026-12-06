#include <blackout/ui/mods/ModCatalog.hpp>

#include <blackout/mods/ModManager.hpp>

#include <sstream>

namespace blackout::ui::mods
{
    namespace
    {
        // The widest a detail line is, in characters.
        constexpr std::size_t LineWidth = 36;
    }

    void ModCatalog::refresh(const blackout::mods::ModManager& manager)
    {
        m_Entries.clear();
        const blackout::mods::Manifest& runtime = manager.runtimeManifest();
        m_Entries.push_back({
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
        for (blackout::mods::ModEntry& mod : manager.entries())
        {
            const blackout::mods::Manifest& info = mod.Package.Info;
            m_Entries.push_back({ info.UUID, info.Name, std::move(mod.Status), mod.Package.Bundled ? "Bundled" : "Mod folder", info.VersionText, info.Author, info.ID, info.Description, std::move(mod.Blocker), std::move(mod.Dependencies), mod.Enabled, info.AlwaysActive, !mod.Reloadable });
        }
    }

    std::vector<std::string> ModCatalog::details(std::size_t index) const
    {
        std::vector<std::string> lines;
        if (index >= m_Entries.size())
        {
            return lines;
        }
        const ModListing& entry = m_Entries[index];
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
