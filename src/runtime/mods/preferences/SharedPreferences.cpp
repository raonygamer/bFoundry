#include "SharedPreferences.hpp"
#include "ModStorage.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

namespace mods
{
    namespace
    {
        using JSON = JSONDocument::JSON;
        using Result = JSONDocument::Result;
        using Path = blackout::PreferenceTables::Path;

        const JSON* child(const JSON& parent, const char* key)
        {
            auto it = key ? parent.find(key) : parent.end();
            return it == parent.end() ? nullptr : &*it;
        }

        JSON& objectAt(JSON& root, Path path)
        {
            auto* table = &root;
            for (auto key : path)
            {
                table = &(*table)[key];
                if (!table->is_object())
                    *table = JSON::object();
            }
            return *table;
        }
    }

    SharedPreferences SharedPreferences::s_Instance;

    void SharedPreferences::load(const std::filesystem::path& legacy)
    {
        const auto state = JSONDocument::read(m_File, m_Values);
        m_Writable = state == Result::Success;
        if (m_Writable)
            return;
        if (state == Result::Missing)
        {
            std::error_code error;
            const bool exists = std::filesystem::exists(legacy, error);
            if (!error && exists)
            {
                std::ifstream input(legacy, std::ios::binary);
                try
                {
                    if (!input)
                        throw std::runtime_error("open failed");
                    auto previous = toml::parse(input);
                    std::ostringstream encoded;
                    encoded << toml::json_formatter(previous);
                    m_Values = JSON::parse(encoded.str());
                }
                catch (const std::exception&)
                {
                    m_API->log("Could not import black.toml. Shared settings will be temporary this session.");
                    return;
                }
            }
            if (!error)
                m_Writable = JSONDocument::initialize(m_File, m_Values) == Result::Success;
        }
        if (!m_Writable)
            m_API->log("Cannot open settings.json. Shared settings will be temporary this session.");
    }

    void SharedPreferences::save()
    {
        std::lock_guard lock(m_Mutex);
        if (!m_Writable || m_Changes.empty())
            return;
        if (JSONDocument::update(m_File, [&](JSON& document)
        {
            document.merge_patch(m_Changes);
            return true;
        }) == Result::Success)
            m_Changes.clear();
        else
            m_API->log("Could not save settings.json. Pending changes will be retried on the next save.");
    }

    void SharedPreferences::set(Path path, const char* key, JSON value)
    {
        if (!key || std::ranges::find(path, nullptr) != path.end())
            return;
        if (value.is_null())
        {
            auto* table = &m_Values;
            for (auto name : path)
            {
                auto it = table->find(name);
                if (it == table->end())
                    return;
                table = &*it;
            }
            if (!table->is_object() || !table->erase(key))
                return;
        }
        else
        {
            auto& table = objectAt(m_Values, path);
            const auto* previous = child(table, key);
            if (previous && (previous->type() == value.type() || (previous->is_number_integer() && value.is_number_integer())) && *previous == value)
                return;
            table[key] = value;
        }
        objectAt(m_Changes, path)[key] = std::move(value);
    }

    void SharedPreferences::read(Path path, blackout::Preference* values, std::size_t count)
    {
        std::lock_guard lock(m_Mutex);
        const auto* table = &std::as_const(m_Values);
        for (auto key : path)
            if (!(table = child(*table, key)))
                return;
        for (std::size_t i = 0; values && i < count; ++i)
        {
            auto& field = values[i];
            const auto* value = child(*table, field.Key);
            if (!value)
                continue;
            using enum blackout::PreferenceType;
            if (field.Type == Boolean && value->is_boolean())
                field.Value = value->get<bool>();
            else if (field.Type == Floating && value->is_number())
                field = blackout::Preference::floating(field.Key, value->get<double>());
            else if (field.Type == Integer && value->is_number_integer() && (!value->is_number_unsigned() || value->get<std::uint64_t>() <= std::numeric_limits<std::int64_t>::max()))
                field.Value = value->get<std::int64_t>();
        }
    }

    void SharedPreferences::write(Path path, const blackout::Preference* values, std::size_t count)
    {
        std::lock_guard lock(m_Mutex);
        for (std::size_t i = 0; values && i < count; ++i)
        {
            const auto& field = values[i];
            using enum blackout::PreferenceType;
            if (field.Type == Boolean)
                set(path, field.Key, field.Value != 0);
            else if (field.Type == Integer)
                set(path, field.Key, field.Value);
            else if (field.Type == Floating && std::isfinite(field.asFloat()))
                set(path, field.Key, field.asFloat());
        }
    }

    bool SharedPreferences::readString(const char* key, char* output, std::size_t size)
    {
        std::lock_guard lock(m_Mutex);
        const auto* value = child(m_Values, key);
        if (!output || !value || !value->is_string())
            return false;
        const auto& string = value->get_ref<const std::string&>();
        if (string.size() >= size || string.find('\0') != string.npos)
            return false;
        std::memcpy(output, string.c_str(), string.size() + 1);
        return true;
    }

    void SharedPreferences::visit(const char* name, void* context, blackout::PreferenceStringTable::Visitor visitor)
    {
        if (!visitor)
            return;
        std::vector<std::pair<std::string, std::string>> entries;
        {
            std::lock_guard lock(m_Mutex);
            const auto* table = child(m_Values, name);
            if (!table || !table->is_object())
                return;
            for (auto& [key, value] : table->items())
                if (value.is_string())
                    entries.emplace_back(key, value.get_ref<const std::string&>());
        }
        for (const auto& [key, value] : entries)
            visitor(context, key.c_str(), value.c_str());
    }

    void SharedPreferences::writeString(const char* table, const char* key, const char* value)
    {
        std::lock_guard lock(m_Mutex);
        set(table ? Path(&table, 1) : Path{}, key, value ? JSON(value) : JSON(nullptr));
    }

    bool SharedPreferences::start(const blackout::ModAPI& api)
    {
        if (host().Version < 4)
            return true; // Earlier hosts publish the shared preference services.
        auto& store = s_Instance;
        store.m_API = &api;
        store.m_File = ModStorage::directory(api) / "settings.json";
        store.load(modsDirectory().parent_path() / "black.toml");
        const auto& platform = host();
        if (platform.Size >= offsetof(blackout::RuntimeHost, SetSystemLinkEndpoint) + sizeof(platform.SetSystemLinkEndpoint) && platform.SetSystemLinkEndpoint)
        {
            const auto* endpoint = child(store.m_Values, "join_ip");
            if (endpoint && endpoint->is_string())
                platform.SetSystemLinkEndpoint(endpoint->get_ref<const std::string&>().c_str());
        }
        static constexpr blackout::Preferences s_Values{ [](blackout::Preference* values, std::size_t size)
        {
            s_Instance.read({}, values, size);
        }, [](const blackout::Preference* values, std::size_t size)
        {
            s_Instance.write({}, values, size);
        } };
        static constexpr blackout::PreferenceTables s_Tables{ [](const char* const* path, std::size_t depth, blackout::Preference* values, std::size_t size)
        {
            if (!depth || path)
                s_Instance.read({ path, depth }, values, size);
        }, [](const char* const* path, std::size_t depth, const blackout::Preference* values, std::size_t size)
        {
            if (!depth || path)
                s_Instance.write({ path, depth }, values, size);
        } };
        static constexpr blackout::PreferenceStrings s_Strings{
            [](const char* key, char* data, std::size_t size)
        {
            return s_Instance.readString(key, data, size);
        },
            [](const char* key, const char* value)
        {
            if (value)
                s_Instance.writeString(nullptr, key, value);
        }
        };
        static constexpr blackout::PreferenceStringTable s_StringTable{
            [](const char* name, void* context, blackout::PreferenceStringTable::Visitor visitor)
        {
            s_Instance.visit(name, context, visitor);
        },
            [](const char* table, const char* key, const char* value)
        {
            if (table)
                s_Instance.writeString(table, key, value);
        }
        };
        static constexpr blackout::PreferenceFile s_File{ []
        {
            s_Instance.save();
        } };
        return api.publishService(blackout::PreferencesService, &s_Values) && api.publishService(blackout::PreferenceTablesService, &s_Tables) && api.publishService(blackout::PreferenceFileService, &s_File) && api.publishService(blackout::PreferenceStringsService, &s_Strings) && api.publishService(blackout::PreferenceStringTableService, &s_StringTable);
    }
}
