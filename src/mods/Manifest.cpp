#include <foundry/Identifier.hpp>
#include <foundry/mods/Manifest.hpp>
#include <runner/ModLibrary.hpp>
#include <runner/package/Input.hpp>
#include <runner/platform/SharedLibrary.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <set>
#include <stdexcept>

namespace foundry::mods
{
    namespace
    {
        /// Parsed package document and its nested values.
        using JSON = nlohmann::json;

        /// Thrown while reading, for read to report.
        struct ManifestError : std::runtime_error
        {
            /// Accepts the diagnostic returned by Manifest::Read.
            using std::runtime_error::runtime_error;
        };

        /// Reads a required, nonblank string without embedded nulls.
        ///
        /// @param object Object containing the property.
        /// @param key Required property name.
        /// @return The original text, throwing ManifestError on missing or invalid input.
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

        /// Tests length and dash positions before choosing a validator.
        ///
        /// @param id Candidate identity.
        /// @return True for a UUID-shaped string, even if its digits are invalid.
        bool LooksLikeUUID(std::string_view id)
        {
            return id.size() == 36 && id[8] == '-' && id[13] == '-' && id[18] == '-' && id[23] == '-';
        }

        /// Validates the canonical hyphenated hex layout.
        ///
        /// @param id Package identity.
        /// @return Lowercase spelling, throwing ManifestError for a malformed or nil UUID.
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

        /// Validates a letter-led name of up to 64 lowercase letters, digits and single internal hyphens.
        ///
        /// @param id Proposed mod name.
        /// @return Unchanged name, throwing ManifestError for an invalid or UUID-shaped ID.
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

        /// Parses the manifest's release number.
        ///
        /// @param text Original version string.
        /// @return Comparable version, throwing ManifestError on invalid input.
        ModVersion Version(const std::string& text)
        {
            const std::optional<ModVersion> parsed = ModVersion::Parse(text);
            if (!parsed)
            {
                throw ManifestError(std::format("{} is no version like 1.0.0", text));
            }
            return *parsed;
        }

        /// Resolves a manifest's activation policy.
        ///
        /// @param text One of `always`, `gameplay` or `frontend`.
        /// @return Selected phase, throwing ManifestError for an unknown spelling.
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

        /// Opens the same bounded document for package discovery and the MODS browser.
        ///
        /// @param path Package-local manifest, loose or archived.
        /// @return Root value or a read error.
        std::expected<JSON, std::string> ReadDocument(const runner::package::Path& path)
        {
            if (path.GetSize() > 1024 * 1024)
                return std::unexpected("manifest exceeds 1 MiB");
            runner::package::Input input(path);
            if (!input)
                return std::unexpected("cannot be read");
            JSON document = JSON::parse(input, nullptr, false);
            if (document.is_discarded())
                return std::unexpected("is no JSON");
            return document;
        }

        /// Checks the schema, package identity, activation constraints and dependency records.
        ///
        /// @param document Root value of mod.json.
        /// @return Owned metadata, throwing ManifestError or a JSON exception for an invalid field.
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
            if (document.contains("api_version"))
            {
                const auto contract = foundry::Version::Parse(Text(document, "api_version"));
                if (!contract || !contract->Major)
                    throw ManifestError("api_version requires major.minor.patch");
                manifest.APIVersion = *contract;
            }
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
            manifest.Namespace = Text(document, "namespace");
            if (!Identifier::IsName(manifest.Namespace))
                throw ManifestError("namespace must be a snake_case name of 1 to 64 characters starting with a letter");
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
                    if (!runner::IsModLibrary(system, name))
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

    std::expected<Manifest, std::string> Manifest::Read(const runner::package::Path& path)
    {
        const auto document = ReadDocument(path);
        if (!document)
            return std::unexpected(document.error());
        try
        {
            return Parse(*document);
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

    std::vector<std::string> Manifest::ReadDeclaredDependencies(const runner::package::Path& path)
    {
        const auto document = ReadDocument(path);
        if (!document)
            return {};
        const auto declarations = document->find("declared_dependencies");
        if (declarations == document->end() || !declarations->is_array())
            return {};

        std::set<std::string_view> seen;
        std::vector<std::string> labels;
        for (const auto& item : *declarations)
        {
            if (!item.is_string())
                continue;
            const std::string_view text = item.get_ref<const std::string&>();
            const auto start = text.find_first_not_of(" \t\r\n");
            if (start == std::string_view::npos)
                continue;
            const auto name = text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
            if (std::ranges::any_of(name, [](unsigned char c)
            {
                return c < 32 || c == 127;
            }) ||
                !seen.insert(name).second)
                continue;
            labels.emplace_back(name);
        }
        return labels;
    }

    std::optional<std::string> Manifest::GetExecutable() const
    {
        const auto system = runner::platform::SharedLibrary::GetSystemName();
        auto found = Executables.find(std::string(system));
        if ((system == "android" || system == "linux-aarch64") && found == Executables.end())
        {
            found = Executables.find("linux");
            if (found != Executables.end() && !runner::IsModLibrary(system, found->second))
                return std::nullopt;
        }
        return found != Executables.end() ? std::optional(found->second) : std::nullopt;
    }
}
