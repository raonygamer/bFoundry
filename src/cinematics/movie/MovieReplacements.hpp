#pragma once
#include <blackout/Cinematics.hpp>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>

namespace cinematics
{
    class MovieReplacements
    {
    public:
        static MovieReplacements& instance();
        bool publish(const blackout::ModAPI& api);
        std::filesystem::path find(std::string_view movie) const;

    private:
        struct Entry
        {
            std::string Owner;
            std::filesystem::path Asset;
            int Priority;
        };

        using Entries = std::multimap<std::string, Entry, std::less<>>;

        struct Registration
        {
            MovieReplacements& Catalog;
            Entries::iterator Entry;
            ~Registration();
        };

        blackout::Handle add(const blackout::ModAPI& owner, const char* movie, const char* asset, int priority);
        static std::string moviePath(std::string_view path);
        mutable std::mutex m_Mutex;
        Entries m_Entries;
    };
}
