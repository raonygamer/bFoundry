#include <foundry/settings/Settings.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace foundry
{
    Settings::Settings(std::filesystem::path settingsPath) :
        file(std::move(settingsPath))
    {
        if (!file.has_filename())
            return;
        std::ifstream stream(file);
        if (!stream)
        {
            return;
        }
        nlohmann::json parsed = nlohmann::json::parse(stream, nullptr, false);
        if (!parsed.is_object())
        {
            Logger::Warn("settings: {}: not JSON object, defaults used", file.string());
            return;
        }
        values = std::move(parsed);
    }

    nlohmann::json& Settings::Value(std::string_view feature, std::string_view name)
    {
        nlohmann::json& section = values[std::string(feature)];
        if (!section.is_object())
        {
            section = nlohmann::json::object();
            changed = true;
        }
        return section[std::string(name)];
    }

    bool Settings::Flag(std::string_view feature, std::string_view name, bool fallback)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_boolean())
        {
            stored = fallback;
            changed = true;
        }
        return stored.get<bool>();
    }

    std::int64_t Settings::Integer(std::string_view feature, std::string_view name, std::int64_t fallback, std::int64_t minimum, std::int64_t maximum)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_number_integer() || stored.get<std::int64_t>() < minimum || stored.get<std::int64_t>() > maximum)
        {
            stored = std::clamp(fallback, minimum, maximum);
            changed = true;
        }
        return stored.get<std::int64_t>();
    }

    double Settings::Real(std::string_view feature, std::string_view name, double fallback)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_number())
        {
            stored = fallback;
            changed = true;
        }
        return stored.get<double>();
    }

    std::string Settings::Text(std::string_view feature, std::string_view name, std::string_view fallback)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_string())
        {
            stored = std::string(fallback);
            changed = true;
        }
        return stored.get<std::string>();
    }

    void Settings::SetFlag(std::string_view feature, std::string_view name, bool setting)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_boolean() || stored.get<bool>() != setting)
        {
            stored = setting;
            changed = true;
        }
    }

    void Settings::SetInteger(std::string_view feature, std::string_view name, std::int64_t setting)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_number_integer() || stored.get<std::int64_t>() != setting)
        {
            stored = setting;
            changed = true;
        }
    }

    void Settings::SetReal(std::string_view feature, std::string_view name, double setting)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_number() || stored.get<double>() != setting)
        {
            stored = setting;
            changed = true;
        }
    }

    void Settings::SetText(std::string_view feature, std::string_view name, std::string_view setting)
    {
        nlohmann::json& stored = Value(feature, name);
        if (!stored.is_string() || stored.get<std::string>() != setting)
        {
            stored = std::string(setting);
            changed = true;
        }
    }

    void Settings::Save()
    {
        if (!changed || !file.has_filename())
        {
            return;
        }
        std::error_code error;
        std::filesystem::create_directories(file.parent_path(), error);
        std::filesystem::path written = file;
        written += ".new";
        {
            std::ofstream stream(written, std::ios::trunc);
            stream << values.dump(4) << '\n';
            if (!stream)
            {
                Logger::Error("settings: write failed: {}", written.string());
                return;
            }
        }
        std::filesystem::rename(written, file, error);
        if (error)
        {
            Logger::Error("settings: write failed: {}: {}", file.string(), error.message());
            return;
        }
        changed = false;
    }
}
