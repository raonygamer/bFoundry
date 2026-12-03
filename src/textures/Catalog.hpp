#pragma once
#include "Image.hpp"
#include "usage/MaterialUsage.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/Textures.hpp>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace textures
{
    // The textures on the game disc, one entry for each distinct content, named after the folder of the container that
    // holds it and the name the game gives it. Built on first use, which reads every container; any thread may ask.
    class Catalog
    {
    public:
        struct Entry
        {
            std::uint64_t Key;
            std::uint32_t Format, Width, Height, Levels; // Format is an Xbox D3DFORMAT
            std::uint32_t Container, Data, Palette;      // where the first copy lies; Palette 0 without one
            std::vector<std::string> Paths;              // every copy, such as levels/level_00/Wallbase1
            std::vector<const char*> Names;              // the same, for the SDK
            std::uint32_t Roles;                         // blackout::TextureRole, of every material that uses it
        };

        // the catalog of one process; built on the first call
        const std::vector<Entry>& entries(const blackout::ModAPI& api);
        // after entries()
        const Entry* find(std::uint64_t key) const;
        // the keys a folder's file or a remap target names: a catalog path, or a bare texture name for every texture
        // called that. Case is ignored
        std::vector<std::uint64_t> resolve(std::string_view target) const;
        // BGRA8 of level 0, read from the disc
        bool read(const blackout::ModAPI& api, const Entry& entry, Image& image);

    private:
        struct Record;

        void build(const blackout::ModAPI& api);
        void scan(const blackout::ModAPI& api, std::uint32_t container, std::vector<Record>& records, MaterialUsage& usage);
        void name(std::vector<Record>& records);

        std::once_flag m_Built;
        std::vector<std::string> m_Containers;
        std::vector<Entry> m_Entries;
        std::unordered_map<std::uint64_t, std::size_t> m_Keys;
        std::unordered_map<std::string, std::vector<std::uint64_t>> m_Paths, m_Names; // lowercase
        std::mutex m_Mutex;                                                           // the container held for reading
        std::vector<std::uint8_t> m_Bytes;
        std::uint32_t m_Held{ ~0u };
    };
}
