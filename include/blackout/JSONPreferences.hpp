#pragma once
#include <blackout/ModAPI.hpp>
#include <string_view>

namespace blackout
{
    enum class PreferenceResult : std::uint32_t
    {
        Success,
        Missing,
        InvalidData,
        Unavailable
    };

    struct JSONPreferences
    {
        using Visitor = void (*)(void*, const char*, std::size_t);
        PreferenceResult (*Read)(const ModAPI*, const char*, void*, Visitor);
        PreferenceResult (*Merge)(const ModAPI*, const char*, std::size_t);

        // An empty JSON Pointer selects the entire document. Bytes are UTF-8 and valid during the visit.
        PreferenceResult read(const ModAPI& api, const char* pointer, void* context, Visitor visitor) const
        {
            return Read(&api, pointer, context, visitor);
        }

        // Apply a JSON Merge Patch object. Omitted members survive and null removes a member.
        PreferenceResult merge(const ModAPI& api, std::string_view patch) const
        {
            return Merge(&api, patch.data(), patch.size());
        }
    };

    inline constexpr char JSONPreferencesService[] = "settings.preferences.json.1";
}
