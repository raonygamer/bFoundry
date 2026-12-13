#include <foundry/mods/Manifest.hpp>

#include <foundry/platform/SharedLibrary.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <set>
#include <stdexcept>

namespace foundry::mods
{
    namespace
    {
        using JSON = nlohmann::json;

        // Thrown while reading, for read to report.
        struct ManifestError : std::runtime_error
        {
            using std::runtime_error::runtime_error;
        };

        std::string Text(const JSON& object, const char* key)
        {
            if (!object.contains(key) || !object.at(key).is_string())
            {
                throw ManifestError(std::format("needs \"{}\" as text", key));
            }
            std::string value = object.at(key).get<std::string>();
            if (value.find_first_not_of(" \r\n\t") == std::string::npos || value.find('\0') != std::string::npos)
            {
                throw ManifestError(std::format("\"{}\" is empty", key));
            }
            return value;
        }

        bool LooksLikeUUID(std::string_view id)
        {
            return id.size() == 36 && id[8] == '-' && id[13] == '-' && id[18] == '-' && id[23] == '-';
        }

        std::string UUID(std::string id)
        {
            if (!LooksLikeUUID(id))
            {
                throw ManifestError(std::format("{} is no UUID", id));
            }
            for (std::size_t i = 0; i < id.size(); i++)
            {
                const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
                if (!dash && !std::isxdigit(static_cast<unsigned char>(id[i])))
                {
                    throw ManifestError(std::format("{} is no UUID", id));
                }
                id[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(id[i])));
            }
            if (id == "00000000-0000-0000-0000-000000000000")
            {
                throw ManifestError("the nil UUID names no mod");
            }
            return id;
        }

        std::string NamedID(std::string id)
        {
            const bool shaped = !id.empty() && id.size() <= 64 && id.front() >= 'a' && id.front() <= 'z' && id.back() != '-' && id.find("--") == std::string::npos &&
                                std::ranges::all_of(id, [](char c)
            {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
            });
            if (!shaped || LooksLikeUUID(id))
            {
                throw ManifestError(std::format("{} is no mod ID: lowercase letters, digits and single hyphens, from a letter", id));
            }
            return id;
        }

        ModVersion Version(const std::string& text)
        {
            const std::optional<ModVersion> parsed = ModVersion::Parse(text);
            if (!parsed)
            {
                throw ManifestError(std::format("{} is no version like 1.0.0", text));
            }
            return *parsed;
        }

        ModActivation Activation(const std::string& text)
        {
            if (text == "always")
            {
                return ModActivation::Always;
            }
            if (text == "gameplay")
            {
                return ModActivation::Gameplay;
            }
            if (text == "frontend")
            {
                return ModActivation::FrontEnd;
            }
            throw ManifestError(std::format("\"activation\" {} is none of always, gameplay and frontend", text));
        }

        Manifest Parse(const JSON& document)
        {
            if (!document.is_object())
            {
                throw ManifestError("is no JSON object");
            }
            if (document.value("schema_version", 0) != 1)
            {
                throw ManifestError("needs \"schema_version\" 1");
            }
            Manifest manifest;
            manifest.APIVersion = document.value("api_version", 0u);
            manifest.IsRuntime = document.value("is_runtime", false);
            manifest.AlwaysActive = document.value("always_active", false);
            manifest.DefaultEnabled = document.value("default_enabled", false);
            manifest.Reloadable = document.value("reloadable", false);
            if (document.contains("activation"))
            {
                manifest.Activation = Activation(Text(document, "activation"));
                if (manifest.Activation != ModActivation::Always && !manifest.Reloadable)
                {
                    throw ManifestError("\"activation\" other than always needs \"reloadable\"");
                }
            }
            if (document.contains("uuid"))
            {
                manifest.UUID = UUID(Text(document, "uuid"));
                manifest.ID = NamedID(Text(document, "id"));
            }
            else
            {
                // Mods named by UUID alone, as the first manifests were.
                manifest.UUID = UUID(Text(document, "id"));
            }
            manifest.Name = Text(document, "name");
            manifest.Author = Text(document, "author");
            manifest.Description = Text(document, "description");
            manifest.VersionText = Text(document, "version");
            manifest.Version = Version(manifest.VersionText);
            if (document.contains("executables"))
            {
                if (!document.at("executables").is_object())
                {
                    throw ManifestError("\"executables\" names each system's library");
                }
                for (const auto& [system, file] : document.at("executables").items())
                {
                    // A file in the package's own folder.
                    const std::string name = file.is_string() ? file.get<std::string>() : std::string();
                    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos)
                    {
                        throw ManifestError(std::format("\"executables\" names no file in the package for {}", system));
                    }
                    manifest.Executables.emplace(system, name);
                }
            }
            if (document.contains("supersedes"))
            {
                if (!manifest.IsRuntime || !document.at("supersedes").is_array())
                {
                    throw ManifestError("\"supersedes\" is a runtime's list");
                }
                std::set<std::string> seen;
                for (const JSON& previous : document.at("supersedes"))
                {
                    std::string identity = UUID(previous.is_string() ? previous.get<std::string>() : std::string());
                    if (identity == manifest.UUID || !seen.insert(identity).second)
                    {
                        throw ManifestError("\"supersedes\" names the runtime itself, or a mod twice");
                    }
                    manifest.Supersedes.push_back(std::move(identity));
                }
            }
            if (document.contains("dependencies"))
            {
                if (!document.at("dependencies").is_array())
                {
                    throw ManifestError("\"dependencies\" is a list");
                }
                std::set<std::string> seen;
                for (const JSON& entry : document.at("dependencies"))
                {
                    if (!entry.is_object() || entry.contains("uuid") == entry.contains("id"))
                    {
                        throw ManifestError("a dependency names its mod by \"id\" or \"uuid\"");
                    }
                    std::string reference = Text(entry, entry.contains("uuid") ? "uuid" : "id");
                    reference = entry.contains("uuid") || LooksLikeUUID(reference) ? UUID(reference) : NamedID(reference);
                    if (reference == manifest.UUID || reference == manifest.ID || !seen.insert(reference).second)
                    {
                        throw ManifestError("a dependency names the mod itself, or a mod twice");
                    }
                    const std::string expression = Text(entry, "version");
                    std::optional<VersionRange> range = VersionRange::Parse(expression);
                    if (!range)
                    {
                        throw ManifestError(std::format("{} is no version range", expression));
                    }
                    manifest.Dependencies.push_back({ std::move(reference), std::move(*range), entry.value("optional", false) });
                }
            }
            return manifest;
        }
    }

    std::expected<Manifest, std::string> Manifest::Read(const std::filesystem::path& path)
    {
        std::ifstream input(path);
        if (!input)
        {
            return std::unexpected("cannot be read");
        }
        const JSON document = JSON::parse(input, nullptr, false);
        if (document.is_discarded())
        {
            return std::unexpected("is no JSON");
        }
        try
        {
            return Parse(document);
        }
        catch (const ManifestError& error)
        {
            return std::unexpected(error.what());
        }
        catch (const JSON::exception& error)
        {
            return std::unexpected(error.what());
        }
    }

    std::optional<std::string> Manifest::GetExecutable() const
    {
        const auto found = Executables.find(std::string(platform::SharedLibrary::GetSystemName()));
        return found != Executables.end() ? std::optional(found->second) : std::nullopt;
    }
}
