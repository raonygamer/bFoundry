#pragma once
#include <blackout/ModAPI.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace textures
{
    struct Folder
    {
        std::string Directory;
        int Priority{};
        bool operator==(const Folder&) const = default;
    };

    // What mods have published. Services are named here and leased only for a call, so a provider can unload.
    class Registry
    {
    public:
        // true when anything that decides an answer changed: publications, a source's revision or a dump switch
        bool refresh(const blackout::ModAPI& api);
        bool empty() const;
        const std::vector<Folder>& folders() const;
        const std::vector<std::string>& sources() const;
        const std::vector<std::string>& dumps() const; // directories being written

    private:
        void collect(const blackout::ModAPI& api);

        std::uint64_t m_Directory{}, m_State{};
        std::vector<Folder> m_Folders;
        std::vector<std::string> m_Sources, m_DumpServices, m_Dumps;
    };
}
