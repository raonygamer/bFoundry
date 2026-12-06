#include <blackout/settings/Settings.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace blackout
{
    Settings::Settings(std::filesystem::path file) :
        m_File(std::move(file))
    {
        std::ifstream stream(m_File);
        if (!stream)
        {
            return;
        }
        nlohmann::json values = nlohmann::json::parse(stream, nullptr, false);
        if (!values.is_object())
        {
            Logger::warn("settings: {}: not a JSON object, using defaults", m_File.string());
            return;
        }
        m_Values = std::move(values);
    }

    nlohmann::json& Settings::value(std::string_view feature, std::string_view name)
    {
        nlohmann::json& section = m_Values[std::string(feature)];
        if (!section.is_object())
        {
            section = nlohmann::json::object();
            m_Changed = true;
        }
        return section[std::string(name)];
    }

    bool Settings::flag(std::string_view feature, std::string_view name, bool fallback)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_boolean())
        {
            stored = fallback;
            m_Changed = true;
        }
        return stored.get<bool>();
    }

    std::int64_t Settings::integer(std::string_view feature, std::string_view name, std::int64_t fallback, std::int64_t minimum, std::int64_t maximum)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_number_integer() || stored.get<std::int64_t>() < minimum || stored.get<std::int64_t>() > maximum)
        {
            stored = std::clamp(fallback, minimum, maximum);
            m_Changed = true;
        }
        return stored.get<std::int64_t>();
    }

    double Settings::real(std::string_view feature, std::string_view name, double fallback)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_number())
        {
            stored = fallback;
            m_Changed = true;
        }
        return stored.get<double>();
    }

    std::string Settings::text(std::string_view feature, std::string_view name, std::string_view fallback)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_string())
        {
            stored = std::string(fallback);
            m_Changed = true;
        }
        return stored.get<std::string>();
    }

    void Settings::setFlag(std::string_view feature, std::string_view name, bool setting)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_boolean() || stored.get<bool>() != setting)
        {
            stored = setting;
            m_Changed = true;
        }
    }

    void Settings::setInteger(std::string_view feature, std::string_view name, std::int64_t setting)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_number_integer() || stored.get<std::int64_t>() != setting)
        {
            stored = setting;
            m_Changed = true;
        }
    }

    void Settings::setReal(std::string_view feature, std::string_view name, double setting)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_number() || stored.get<double>() != setting)
        {
            stored = setting;
            m_Changed = true;
        }
    }

    void Settings::setText(std::string_view feature, std::string_view name, std::string_view setting)
    {
        nlohmann::json& stored = value(feature, name);
        if (!stored.is_string() || stored.get<std::string>() != setting)
        {
            stored = std::string(setting);
            m_Changed = true;
        }
    }

    void Settings::save()
    {
        if (!m_Changed)
        {
            return;
        }
        std::error_code error;
        std::filesystem::create_directories(m_File.parent_path(), error);
        std::filesystem::path written = m_File;
        written += ".new";
        {
            std::ofstream stream(written, std::ios::trunc);
            stream << m_Values.dump(4) << '\n';
            if (!stream)
            {
                Logger::error("settings: write failed: {}", written.string());
                return;
            }
        }
        std::filesystem::rename(written, m_File, error);
        if (error)
        {
            Logger::error("settings: write failed: {}: {}", m_File.string(), error.message());
            return;
        }
        m_Changed = false;
    }
}
