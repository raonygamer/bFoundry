#include "ModStorage.hpp"
#include "JSONDocument.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"

namespace mods
{
    const blackout::JSONPreferences& ModStorage::service()
    {
        using Result = JSONDocument::Result;
        using JSON = JSONDocument::JSON;
        static const blackout::JSONPreferences s_Service{
            [](const blackout::ModAPI* api, const char* key, void* context, blackout::JSONPreferences::Visitor visit)
        {
            try
            {
                const auto path = preferencePath(api);
                if (path.empty() || !key || !visit)
                    return Result::Unavailable;
                JSON document;
                if (auto status = JSONDocument::read(path, document); status != Result::Success)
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
                const auto path = preferencePath(api);
                if (path.empty())
                    return Result::Unavailable;
                if (!bytes || !count)
                    return Result::InvalidData;
                const auto patch = JSON::parse(bytes, bytes + count, nullptr, false);
                if (!patch.is_object())
                    return Result::InvalidData;
                return JSONDocument::update(path, [&](JSON& document)
                {
                    document.merge_patch(patch);
                    return true;
                });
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
