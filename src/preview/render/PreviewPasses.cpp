#include "PreviewPasses.hpp"
#include <algorithm>

namespace preview
{
    void PreviewPasses::record(const blackout::PreviewFrame& frame)
    {
        blackout::ServiceRef<blackout::ServiceDirectory> directory(m_API, blackout::ServiceDirectoryService);
        if (!directory)
            return;
        // the names are looked for again only once the services have changed
        if (const auto revision = directory->revision(); revision != m_Revision)
        {
            m_Names.clear();
            directory->visit(blackout::PreviewPassPrefix, &m_Names, [](void* names, const char* name)
            {
                static_cast<std::vector<std::string>*>(names)->emplace_back(name);
            });
            std::ranges::sort(m_Names);
            m_Revision = revision;
        }
        for (const auto& name : m_Names)
            if (blackout::ServiceRef<blackout::PreviewPass> pass(m_API, name.c_str()); pass)
                pass->record(frame);
    }
}
