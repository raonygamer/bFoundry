#include <foundry/mods/ModDirectory.hpp>

#include <foundry/mods/ModVersion.hpp>
#include <foundry/platform/HTTPS.hpp>
#include <runner/platform/SharedLibrary.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <runner/package/Input.hpp>
#include <set>
#include <sstream>
#include <stdexcept>

namespace foundry::mods
{
    namespace
    {
        using JSON = nlohmann::json;                         ///< mod.io wire format.
        constexpr std::uint64_t MaxJSON = 8u << 20;          ///< Metadata bytes per page.
        constexpr std::uint64_t MaxDownload = 1024ull << 20; ///< Compressed package budget.
        constexpr std::size_t PageSize = 100;                ///< Maximum requested profiles per response.
        constexpr std::size_t MaxProfiles = 2000;            ///< Limit on title memory and API calls for a single refresh.
        constexpr std::string_view Scheme = "https://";      ///< Only transport accepted by the browser.

        /// @return Service platform name shared by listing, history and revision checks.
        std::string_view Platform()
        {
            const auto host = runner::platform::SharedLibrary::GetSystemName();
            return host.starts_with("linux") ? "linux" : host;
        }

        /// Performs a bounded download, validating every redirect before connecting.
        ///
        /// @param url Current service URL.
        /// @param output Destination for the successful response.
        /// @param limit Maximum body size.
        /// @param stop Cooperative cancellation from runtime shutdown.
        void Transfer(std::string url, std::ostream& output, std::uint64_t limit, std::stop_token stop)
        {
            for (unsigned attempt = 0; attempt < 5 && !stop.stop_requested(); ++attempt)
            {
                if (!ModDirectory::IsAllowed(url))
                    throw std::runtime_error("Untrusted mod.io address");
                const auto path = url.find('/', Scheme.size());
                platform::HTTPSRequest request = { url.substr(Scheme.size(), path - Scheme.size()), url.substr(path), output, limit, stop };
                if (request.Host.ends_with(".modapi.io"))
                    request.Header = { "X-Modio-Platform", std::string(Platform()) };
                url = request.Get();
                if (url.empty())
                    return;
                if (url.starts_with('/') && !url.starts_with("//"))
                    url = std::string(Scheme) + request.Host + url;
            }
            throw std::runtime_error("Download interrupted");
        }

        /// Parses a bounded API response without exposing request data in parse errors.
        ///
        /// @param fetch Selected transport.
        /// @param url Request destination.
        /// @param stop Shutdown token.
        /// @return Root object, throwing on malformed input.
        JSON Request(const ModDirectory::Fetch& fetch, std::string url, std::stop_token stop)
        {
            std::ostringstream body;
            fetch(std::move(url), body, MaxJSON, stop);
            auto parsed = JSON::parse(body.view(), nullptr, false);
            if (!parsed.is_object())
                throw std::runtime_error("Invalid mod.io response");
            return parsed;
        }

        /// Iterates public results without trusting the server to advance the offset.
        ///
        /// @tparam Visitor Consumer of one result.
        /// @param fetch Request transport.
        /// @param query Endpoint with key and sort order.
        /// @param stop Runtime shutdown or superseded request.
        /// @param visit Called once per row in response order.
        template <class Visitor>
        void Pages(const ModDirectory::Fetch& fetch, const std::string& query, std::stop_token stop, Visitor visit)
        {
            std::size_t offset = 0;
            for (;;)
            {
                if (stop.stop_requested())
                    throw std::runtime_error("Request cancelled");
                const auto page = Request(fetch, std::format("{}&_limit={}&_offset={}", query, PageSize, offset), stop);
                if (!page.contains("data") || !page["data"].is_array() || page["data"].size() > PageSize || !page.contains("result_total") || !page["result_total"].is_number_unsigned() || !page.contains("result_offset") || page["result_offset"] != offset)
                    throw std::runtime_error("Invalid mod.io page");
                const auto total = page["result_total"].get<std::uint64_t>();
                if (total > MaxProfiles || offset + page["data"].size() > MaxProfiles)
                    throw std::runtime_error("Catalogue limit reached");
                for (const auto& row : page["data"])
                    visit(row);
                offset += page["data"].size();
                if (offset >= total)
                    return;
                if (page["data"].empty())
                    throw std::runtime_error("Incomplete mod.io page");
            }
        }

        /// Keeps untrusted display text within a bounded field.
        ///
        /// @param value Profile text.
        /// @param limit Byte budget.
        /// @param multiline Retain line breaks in long descriptions.
        /// @return Plain text without other control characters.
        std::string Plain(std::string value, std::size_t limit, bool multiline = false)
        {
            if (value.size() > limit)
            {
                while (limit && (static_cast<unsigned char>(value[limit]) & 0xc0) == 0x80)
                    --limit;
                value.resize(limit);
            }
            std::ranges::replace_if(value, [multiline](unsigned char ch)
            {
                return (ch < 32 && !(multiline && ch == '\n')) || ch == 127;
            }, ' ');
            return value;
        }

        /// Reads a published revision without carrying links into the interface.
        ///
        /// @param file Current or historical file from the provider.
        /// @param profile Expected owner.
        /// @param live Optional platform to active file mappings on the parent profile.
        /// @return Public metadata for a clean file belonging to this mod.
        std::optional<PublishedFile> Revision(const JSON& file, std::uint64_t profile, const JSON* live = nullptr)
        {
            try
            {
                if (!file.at("id").is_number_unsigned() || !file.at("filesize").is_number_unsigned() || file.at("mod_id") != profile || file.at("virus_positive") != 0 || file.at("virus_status") != 1)
                    return {};
                PublishedFile result;
                result.ID = file.at("id").get<std::uint64_t>();
                result.Size = file.at("filesize").get<std::uint64_t>();
                if (!result.ID || !result.Size)
                    return {};
                result.Name = Plain(file.value("filename", std::string()), 128);
                if (file.contains("version") && file["version"].is_string())
                    result.Version = Plain(file["version"].get<std::string>(), 32);
                const auto date = file.contains("date_added") && file["date_added"].is_number_unsigned() ? file["date_added"].get<std::uint64_t>() : 0;
                if (date > 0 && date < 253402300800ll)
                {
                    using namespace std::chrono;
                    const year_month_day day(floor<days>(sys_seconds(seconds(date))));
                    result.Date = std::format("{:04}-{:02}-{:02}", static_cast<int>(day.year()), static_cast<unsigned>(day.month()), static_cast<unsigned>(day.day()));
                }
                const bool published = live && live->is_array() && !live->empty();
                const JSON* targets = published ? live : nullptr;
                if (!targets && file.contains("platforms"))
                    targets = &file["platforms"];
                if (targets && !targets->empty())
                {
                    if (!targets->is_array() || targets->size() > 32)
                        return {};
                    result.Compatible = false;
                    std::set<std::string> names;
                    for (const auto& target : *targets)
                    {
                        if (published ? target.at("modfile_live") != result.ID : target.at("status") != 1)
                            continue;
                        auto name = target.at("platform").get<std::string>();
                        if (name.empty() || name.size() > 24 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos || !names.insert(name).second)
                            continue;
                        if (!result.Platforms.empty())
                            result.Platforms += "   /   ";
                        result.Platforms += name;
                        result.Compatible |= name == Platform();
                    }
                }
                return result;
            }
            catch (const JSON::exception&)
            {
                return {};
            }
        }

        /// Interprets a public profile, excluding hidden, inactive, unsafe and malformed files.
        ///
        /// @param profile One mod from the game's API.
        /// @param game Expected game.
        /// @return Presentation data or no release if the mod is unavailable.
        std::optional<ModRelease> Read(const JSON& profile, std::uint64_t game)
        {
            try
            {
                if (!profile.at("id").is_number_unsigned() || profile.at("game_id") != game || profile.at("status") != 1 || profile.at("visible") != 1 || profile.value("price", 0) != 0)
                    return {};
                const auto& file = profile.at("modfile");
                ModRelease release;
                release.ID = profile.at("id").get<std::uint64_t>();
                auto revision = Revision(file, release.ID, profile.contains("platforms") ? &profile["platforms"] : nullptr);
                if (!revision)
                    return {};
                release.File = revision->ID;
                release.Size = revision->Size;
                release.Version = file.at("version").get<std::string>();
                release.Name = Plain(profile.at("name").get<std::string>(), 128);
                release.Author = Plain(profile.at("submitted_by").at("username").get<std::string>(), 96);
                release.Summary = Plain(profile.at("summary").get<std::string>(), 1024);
                if (!release.ID || !release.File || !release.Size || release.Size > MaxDownload || release.Name.empty() || release.Version.size() > 32 || !ModVersion::Parse(release.Version) || release.Version != Plain(release.Version, 32))
                    return {};
                auto details = std::make_shared<ModProfile>();
                details->Active = std::move(*revision);
                if (profile.contains("description_plaintext") && profile["description_plaintext"].is_string())
                    details->Description = Plain(profile["description_plaintext"].get<std::string>(), 32768, true);
                release.Details = std::move(details);
                return release;
            }
            catch (const JSON::exception&)
            {
                return {};
            }
        }
    }

    bool ModDirectory::Accepts(std::uint64_t profile, std::string_view uuid) const noexcept
    {
        for (const auto& [id, bound] : sources)
            if (id == profile || uuid == bound)
                return id == profile && uuid == bound;
        return true;
    }

    bool ModDirectory::IsAllowed(std::string_view url)
    {
        if (!url.starts_with(Scheme) || url.size() > 8192 || std::ranges::any_of(url, [](unsigned char c)
        {
            return c < 33 || c > 126 || c == '\\' || c == '#';
        }))
            return false;
        url.remove_prefix(Scheme.size());
        const auto path = url.find('/');
        if (path == std::string_view::npos)
            return false;
        const auto host = url.substr(0, path);
        if (host.empty() || host.starts_with('.') || host.find("..") != std::string_view::npos || host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-.") != std::string_view::npos)
            return false;
        return host == "mod.io" || host.ends_with(".mod.io") || host.ends_with(".modapi.io") || host.ends_with(".modcdn.io");
    }

    ModDirectory ModDirectory::Open(const std::filesystem::path& mods, const runner::package::Path& assets, Fetch transfer)
    {
        const auto local = mods / "data" / "bfoundry" / "modio.json";
        runner::package::Input input(std::filesystem::exists(local) ? runner::package::Path(local) : assets / "modio.json");
        if (!input)
            throw std::runtime_error("mod.io is not configured");
        try
        {
            const auto config = JSON::parse(input);
            ModDirectory directory;
            if (!config.at("game_id").is_number_unsigned())
                throw std::runtime_error("Invalid mod.io game");
            directory.game = config.at("game_id").get<std::uint64_t>();
            directory.key = config.at("api_key").get<std::string>();
            if (!directory.game || directory.key.size() != 32 || directory.key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != std::string::npos)
                throw std::runtime_error("Invalid mod.io settings");
            directory.endpoint = std::format("https://g-{}.modapi.io/v1/games/{}/mods", directory.game, directory.game);
            directory.fetch = transfer ? std::move(transfer) : Fetch(Transfer);
            if (config.contains("sources"))
            {
                if (!config.at("sources").is_object())
                    throw std::runtime_error("Invalid mod.io sources");
                std::set<std::uint64_t> used;
                for (const auto& [uuid, id] : config.at("sources").items())
                {
                    if (!id.is_number_unsigned() || uuid.size() != 36 || uuid.find_first_not_of("0123456789abcdef-") != std::string::npos)
                        throw std::runtime_error("Invalid mod.io sources");
                    const auto profile = id.get<std::uint64_t>();
                    if (!profile || !used.insert(profile).second)
                        throw std::runtime_error("Invalid mod.io sources");
                    directory.sources.emplace_back(profile, uuid);
                }
            }
            return directory;
        }
        catch (const JSON::exception&)
        {
            throw std::runtime_error("Invalid mod.io settings");
        }
    }

    std::vector<ModRelease> ModDirectory::Browse(std::stop_token stop) const
    {
        std::vector<ModRelease> result;
        std::set<std::uint64_t> seen;
        Pages(fetch, std::format("{}?api_key={}&_sort=id", endpoint, key), stop, [&](const JSON& profile)
        {
            auto release = Read(profile, game);
            if (!release || !seen.insert(release->ID).second)
                return;
            for (const auto& [id, uuid] : sources)
                if (id == release->ID)
                    release->UUID = uuid;
            result.push_back(std::move(*release));
        });
        return result;
    }

    std::vector<PublishedFile> ModDirectory::Files(std::uint64_t profile, std::stop_token stop) const
    {
        std::vector<PublishedFile> result;
        std::set<std::uint64_t> seen;
        Pages(fetch, std::format("{}/{}/files?api_key={}&_sort=-date_added", endpoint, profile, key), stop, [&](const JSON& file)
        {
            auto revision = Revision(file, profile);
            if (revision && seen.insert(revision->ID).second)
                result.push_back(std::move(*revision));
        });
        return result;
    }

    void ModDirectory::Download(const ModRelease& release, std::ostream& output, std::stop_token stop) const
    {
        const auto trusted = std::ranges::find_if(sources, [&](const auto& source)
        {
            return source.first == release.ID;
        });
        if (release.UUID != (trusted == sources.end() ? std::string() : trusted->second))
            throw std::runtime_error("Invalid mod.io source");
        const auto url = std::format("{}/{}?api_key={}", endpoint, release.ID, key);
        const auto profile = Request(fetch, url, stop);
        const auto current = Read(profile, game);
        if (!current || !current->Details->Active.Compatible || current->ID != release.ID || current->File != release.File || current->Version != release.Version || current->Size != release.Size || current->Author != release.Author)
            throw std::runtime_error("Release changed. Refresh the list");
        const auto& file = profile.at("modfile");
        if (!file.contains("download") || !file["download"].contains("binary_url") || !file["download"]["binary_url"].is_string())
            throw std::runtime_error("Public download unavailable");
        const auto address = file["download"]["binary_url"].get<std::string>();
        if (!IsAllowed(address))
            throw std::runtime_error("Invalid download address");
        fetch(address, output, release.Size, stop);
        if (!output || output.tellp() != static_cast<std::streamoff>(release.Size))
            throw std::runtime_error("Incomplete mod.io download");
    }
}
