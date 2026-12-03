#include "Registry.hpp"
#include <algorithm>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/Textures.hpp>

namespace textures
{
    namespace
    {
        std::vector<std::string> names(const blackout::ServiceDirectory& directory, const char* prefix)
        {
            std::vector<std::string> result;
            directory.visit(prefix, &result, [](void* out, const char* name)
            {
                static_cast<std::vector<std::string>*>(out)->emplace_back(name);
            });
            std::ranges::sort(result);
            return result;
        }
    }

    bool Registry::refresh(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::ServiceDirectory> directory(api, blackout::ServiceDirectoryService);
        if (!directory)
            return false;
        bool changed = false;
        if (const auto revision = directory->revision(); revision != m_Directory)
        {
            m_Directory = revision;
            const auto folders = m_Folders;
            const auto sources = m_Sources;
            const auto files = m_Files;
            const auto dumps = m_DumpServices;
            collect(api);
            changed = folders != m_Folders || sources != m_Sources || files != m_Files || dumps != m_DumpServices;
        }
        std::uint64_t state = 0xcbf29ce484222325ull;
        const auto mix = [&](std::uint64_t value)
        {
            state = (state ^ value) * 0x100000001b3ull;
        };
        for (const auto& name : m_Sources)
            if (blackout::ServiceRef<blackout::TextureSource> source(api, name.c_str()); source && source->Revision)
                mix(source->Revision());
        std::uint64_t arrivals = 0;
        for (const auto& name : m_Files)
            if (blackout::ServiceRef<blackout::TextureFiles> files(api, name.c_str()); files)
            {
                mix(files->Revision());
                arrivals += files->Arrivals();
            }
        m_Arrivals = arrivals;
        m_Dumps.clear();
        for (const auto& name : m_DumpServices)
            if (blackout::ServiceRef<blackout::TextureDump> dump(api, name.c_str()); dump && dump->Directory && dump->Enabled && dump->Enabled())
            {
                m_Dumps.emplace_back(dump->Directory);
                mix(std::hash<std::string>{}(m_Dumps.back()));
            }
        changed |= state != m_State;
        m_State = state;
        return changed;
    }

    void Registry::collect(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::ServiceDirectory> directory(api, blackout::ServiceDirectoryService);
        m_Folders.clear();
        for (const auto& name : names(*directory, blackout::TextureFolder::Prefix))
            if (blackout::ServiceRef<blackout::TextureFolder> folder(api, name.c_str()); folder && folder->Directory)
                m_Folders.push_back({ folder->Directory, folder->Priority });
        std::ranges::stable_sort(m_Folders, std::ranges::greater{}, &Folder::Priority);
        m_Sources = names(*directory, blackout::TextureSource::Prefix);
        m_Files = names(*directory, blackout::TextureFiles::Prefix);
        m_DumpServices = names(*directory, blackout::TextureDump::Prefix);
    }

    bool Registry::empty() const
    {
        return m_Folders.empty() && m_Sources.empty() && m_Files.empty() && m_Dumps.empty();
    }

    const std::vector<Folder>& Registry::folders() const
    {
        return m_Folders;
    }

    const std::vector<std::string>& Registry::sources() const
    {
        return m_Sources;
    }

    const std::vector<std::string>& Registry::files() const
    {
        return m_Files;
    }

    std::uint64_t Registry::arrivals() const
    {
        return m_Arrivals;
    }

    const std::vector<std::string>& Registry::dumps() const
    {
        return m_Dumps;
    }
}
