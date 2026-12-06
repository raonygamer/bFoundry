#pragma once

#include <blackout/Export.hpp>

#include <string>
#include <vector>

namespace blackout::mods
{
    class ModManager;
}

namespace blackout::ui::mods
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

        bool canToggle() const noexcept
        {
            return !Runtime && !AlwaysActive && Blocker.empty();
        }
    };

    // The runtime, first, then the installed mods, as the MODS page lists them and details
    // the one focused.
    class BLACKOUT_API ModCatalog
    {
    public:
        void refresh(const blackout::mods::ModManager& manager);

        const std::vector<ModListing>& entries() const noexcept
        {
            return m_Entries;
        }

        // The details of the mod at index, a line each, wrapped to the page's column.
        std::vector<std::string> details(std::size_t index) const;

    private:
        std::vector<ModListing> m_Entries;
    };
}
