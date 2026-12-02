#pragma once
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <blackout/ModsMenu.hpp>

namespace mods
{
    class ModEntryView
    {
        std::vector<const char*> m_Dependencies;

    public:
        blackout::ModMenuEntry Entry;

        explicit ModEntryView(const ModInfo& mod)
        {
            for (const auto& dep : mod.Dependencies) m_Dependencies.push_back(dep.c_str());
            Entry = { mod.UUID.c_str(), mod.ID.c_str(), mod.Name.c_str(), mod.Version.c_str(), mod.Author.c_str(), mod.Description.c_str(), mod.Status.c_str(), mod.DisableBlocker.c_str(), m_Dependencies.data(), m_Dependencies.size(), mod.Enabled, mod.RequiresRestart, mod.PendingRestart, mod.AlwaysActive, mod.Bundled };
        }

        ModEntryView(const ModEntryView&) = delete;
        ModEntryView& operator=(const ModEntryView&) = delete;
    };
}
