#pragma once
#include <blackout/JSONPreferences.hpp>
#include <filesystem>
#include <functional>
#include <json.hpp>

namespace mods
{
    class JSONDocument
    {
    public:
        using Result = blackout::PreferenceResult;
        using JSON = nlohmann::json;
        static Result read(const std::filesystem::path& path, JSON& value);
        static Result readOrImport(const std::filesystem::path& path, const std::filesystem::path& previous, JSON& value);
        // Atomically install the initial object or load the winner of a concurrent initialization.
        static Result initialize(const std::filesystem::path& path, JSON& value);
        static Result update(const std::filesystem::path& path, const std::function<bool(JSON&)>& edit, const std::filesystem::path& previous = {});
    };
}
