#include "ModStorage.hpp"
#include "JSONDocument.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"

namespace mods
{
    namespace
    {
        namespace fs = std::filesystem;

        struct PreferenceFiles
        {
            fs::path Current, Previous;
        };

        fs::path dataDirectory(StorageIdentity identity)
        {
            return identity.Name.empty() ? fs::path{} : modsDirectory().parent_path() / "data" / "mods" / identity.Name;
        }

        PreferenceFiles preferenceFiles(const blackout::ModAPI* owner)
        {
            const auto identity = storageIdentity(owner);
            if (identity.UUID.empty())
                return {};
            return { dataDirectory(identity) / "preferences.json", modsDirectory().parent_path() / "preferences" / (std::string(identity.UUID) + ".json") };
        }
    }

    fs::path ModStorage::directory(const blackout::ModAPI& owner)
    {
        return dataDirectory(storageIdentity(&owner));
    }

    const blackout::ModData& ModStorage::directories()
    {
        static constexpr blackout::ModData s_Directories{ [](const blackout::ModAPI* owner, void* context, blackout::ModData::Visitor visitor)
        {
            try
            {
                const auto path = dataDirectory(storageIdentity(owner));
                if (path.empty() || !visitor)
                    return false;
                std::filesystem::create_directories(path);
                const auto utf8 = path.u8string();
                visitor(context, reinterpret_cast<const char*>(utf8.c_str()));
                return true;
            }
            catch (...)
            {
                return false;
            }
        } };
        return s_Directories;
    }

    const blackout::JSONPreferences& ModStorage::service()
    {
        using Result = JSONDocument::Result;
        using JSON = JSONDocument::JSON;
        static const blackout::JSONPreferences s_Service{
            [](const blackout::ModAPI* api, const char* key, void* context, blackout::JSONPreferences::Visitor visit)
        {
            try
            {
                const auto files = preferenceFiles(api);
                if (files.Current.empty() || !key || !visit)
                    return Result::Unavailable;
                JSON document;
                if (auto status = JSONDocument::readOrImport(files.Current, files.Previous, document); status != Result::Success)
                    return status;
                const JSON::json_pointer pointer(key);
                if (!document.contains(pointer))
                    return Result::Missing;
                const auto value = document.at(pointer).dump();
                visit(context, value.data(), value.size());
                return Result::Success;
            }
            catch (const JSON::exception&)
            {
                return Result::InvalidData;
            }
            catch (...)
            {
                return Result::Unavailable;
            }
        },
            [](const blackout::ModAPI* api, const char* bytes, std::size_t count)
        {
            try
            {
                const auto files = preferenceFiles(api);
                if (files.Current.empty())
                    return Result::Unavailable;
                if (!bytes || !count)
                    return Result::InvalidData;
                const auto patch = JSON::parse(bytes, bytes + count, nullptr, false);
                if (!patch.is_object())
                    return Result::InvalidData;
                return JSONDocument::update(files.Current, [&](JSON& document)
                {
                    document.merge_patch(patch);
                    return true;
                }, files.Previous);
            }
            catch (...)
            {
                return Result::Unavailable;
            }
        }
        };
        return s_Service;
    }
}
