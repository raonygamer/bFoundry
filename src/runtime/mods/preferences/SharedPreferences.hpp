#pragma once
#include "JSONDocument.hpp"
#include <blackout/PreferenceStringTable.hpp>
#include <blackout/PreferenceStrings.hpp>
#include <blackout/PreferenceTables.hpp>
#include <mutex>

namespace mods
{
    class SharedPreferences
    {
    public:
        static bool start(const blackout::ModAPI& api);

    private:
        using JSON = JSONDocument::JSON;
        using Path = blackout::PreferenceTables::Path;
        static SharedPreferences s_Instance;
        std::filesystem::path m_File;
        const blackout::ModAPI* m_API{};
        std::mutex m_Mutex;
        JSON m_Values = JSON::object();
        JSON m_Changes = JSON::object();
        bool m_Writable{};
        void load(const std::filesystem::path& legacy);
        void save();
        void set(Path path, const char* key, JSON value);
        void read(Path path, blackout::Preference* values, std::size_t count);
        void write(Path path, const blackout::Preference* values, std::size_t count);
        bool readString(const char* key, char* output, std::size_t size);
        void visit(const char* table, void* context, blackout::PreferenceStringTable::Visitor visitor);
        void writeString(const char* table, const char* key, const char* value);
    };
}
