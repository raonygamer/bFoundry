#pragma once

#include <foundry/Export.hpp>

#include <string>
#include <vector>

namespace foundry::mods
{
    class ModManager;
}

namespace foundry::ui::mods
{
    // A mod as the MODS page lists it.
    struct ModListing
    {
        std::string UUID, Name, Status, Source, Version, Author, ID, Description, Blocker;
        std::vector<std::string> Dependencies;
        bool Enabled = false;
        bool AlwaysActive = false;
        // Whether turning it on or off waits for the next run.
        bool RequiresRestart = false;
        // Whether it is the runtime, which loads the others.
        bool Runtime = false;

        bool CanToggle() const noexcept
        {
            return !Runtime && !AlwaysActive && Blocker.empty();
        }
    };

    // The runtime, first, then the installed mods, as the MODS page lists them and details
    // the one focused.
    class FOUNDRY_API ModCatalog
    {
    public:
        void Refresh(const foundry::mods::ModManager& manager);

        const std::vector<ModListing>& GetEntries() const noexcept
        {
            return entries;
        }

        // The details of the mod at index, a line each, wrapped to the page's column.
        std::vector<std::string> Details(std::size_t index) const;

    private:
        std::vector<ModListing> entries;
    };
}
