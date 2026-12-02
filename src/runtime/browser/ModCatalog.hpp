#pragma once
#include <blackout/ModsMenu.hpp>
#include <string>
#include <vector>

namespace runtime
{
    struct Entry
    {
        std::string UUID, Name, Status, Source, Version, Author, ID, Description, Blocker;
        std::vector<std::string> Dependencies;
        bool Enabled{}, AlwaysActive{}, RequiresRestart{};

        bool canToggle() const
        {
            return !AlwaysActive && Blocker.empty();
        }
    };

    class ModCatalog
    {
    public:
        void refresh(const blackout::ModsMenu& menu);

        const std::vector<Entry>& entries() const
        {
            return m_Entries;
        }

        std::vector<std::string> details(std::size_t index) const;

    private:
        std::vector<Entry> m_Entries;
    };
}
