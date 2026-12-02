#include "ModCatalog.hpp"
#include <sstream>

namespace runtime
{
    void ModCatalog::refresh(const blackout::ModsMenu& menu)
    {
        m_Entries.clear();
        menu.visit(this, [](void* context, const blackout::ModMenuEntry& mod)
        {
            auto& entries = static_cast<ModCatalog*>(context)->m_Entries;
            Entry entry{ mod.UUID, mod.Name, mod.Status, mod.Bundled ? "Bundled" : "Mod folder", mod.Version, mod.Author, mod.ID, mod.Description, mod.DisableBlocker };
            for (std::size_t i = 0; i < mod.DependencyCount; ++i) entry.Dependencies.emplace_back(mod.Dependencies[i]);
            entry.Enabled = mod.Enabled;
            entry.AlwaysActive = mod.AlwaysActive;
            entry.RequiresRestart = mod.RequiresRestart;
            entries.push_back(std::move(entry));
        });
    }

    std::vector<std::string> ModCatalog::details(std::size_t index) const
    {
        std::vector<std::string> lines;
        if (index >= m_Entries.size())
            return lines;
        const auto& e = m_Entries[index];
        const auto append = [&](const std::string& text)
        {
            std::istringstream words(text);
            std::string line;
            for (std::string word; words >> word;)
            {
                if (!line.empty() && line.size() + 1 + word.size() > 36)
                {
                    lines.push_back(std::move(line));
                    line.clear();
                }
                if (!line.empty())
                    line += ' ';
                line += word;
            }
            if (!line.empty())
                lines.push_back(std::move(line));
        };
        append(e.Name);
        append(e.Status);
        append(e.Source);
        append("Version " + e.Version + "  /  " + e.Author);
        if (!e.ID.empty())
            append(e.ID);
        lines.emplace_back();
        append(e.Description);
        lines.emplace_back();
        if (e.RequiresRestart && !e.AlwaysActive)
            append("Changes require a restart");
        if (!e.Blocker.empty())
            append("In use by " + e.Blocker);
        for (const auto& dep : e.Dependencies) append(dep);
        return lines;
    }
}
