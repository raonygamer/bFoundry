#include <foundry/updates/Release.hpp>

#include <foundry/mods/ModVersion.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <format>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace foundry::updates
{
    namespace
    {
        constexpr std::string_view Repository = "/raonygamer/bRunner/releases"; ///< Only this repository supplies the executable.
        constexpr std::uint64_t MaxDownload = 256ull << 20;                     ///< Limit for a desktop installer or Android APK.

        /// @param version Canonical release number without a tag prefix.
        /// @return Numeric version, throwing on metadata, prereleases or ambiguous filename components.
        mods::ModVersion Parse(std::string_view version)
        {
            const auto number = mods::ModVersion::Parse(version);
            if (!number || version != std::format("{}.{}.{}", number->Major, number->Minor, number->Patch))
                throw std::runtime_error("Invalid runner version");
            return *number;
        }

        /// @param target Actual process architecture and operating system.
        /// @param version Version being offered.
        /// @return Exact first-party asset name. Desktop builds use the same ZIP directory layout.
        std::string Asset(const Target& target, std::string_view version)
        {
            if (target.System == "android" && target.Architecture == "aarch64")
                return std::format("bRunner-{}-android-aarch64.apk", version);
            if ((target.System == "linux" || target.System == "windows") && target.Architecture == "amd64")
                return std::format("bRunner-{}-{}-amd64.zip", version, target.System);
            return {};
        }

        /// @param digest Release API's algorithm-prefixed file digest.
        /// @return The expected SHA-256 value, or an empty string for an unverifiable asset.
        std::string Digest(std::string_view digest)
        {
            if (!digest.starts_with("sha256:") || digest.size() != 71)
                return {};
            digest.remove_prefix(7);
            if (digest.find_first_not_of("0123456789abcdef") != std::string_view::npos)
                return {};
            return std::string(digest);
        }

        /// @param url Absolute location returned for a GitHub asset request.
        /// @param request Receives the new destination only after validation.
        void Redirect(std::string_view url, platform::HTTPSRequest& request)
        {
            constexpr std::string_view Prefix = "https://";
            if (!url.starts_with(Prefix) || url.size() > 16384 || std::ranges::any_of(url, [](unsigned char c)
            {
                return c <= 32 || c >= 127 || c == '\\' || c == '#';
            }))
                throw std::runtime_error("Invalid release redirect");
            url.remove_prefix(Prefix.size());
            const auto path = url.find('/');
            const auto host = url.substr(0, path);
            if (path == std::string_view::npos || (host != "release-assets.githubusercontent.com" && host != "objects.githubusercontent.com" && host != "github-releases.githubusercontent.com"))
                throw std::runtime_error("Unexpected release host");
            request.Host = host;
            request.Path = url.substr(path);
        }
    }

    std::string Release::GetPage() const
    {
        return std::format("https://github.com{}/tag/v{}", Repository, Version);
    }

    ReleaseClient::ReleaseClient(Fetch transfer) :
        fetch(std::move(transfer))
    {
        if (!fetch)
            fetch = &platform::HTTPSRequest::Get;
    }

    std::optional<Release> ReleaseClient::Check(const Target& target, std::stop_token stop) const
    {
        std::ostringstream output;
        platform::HTTPSRequest request = { "api.github.com", std::format("/repos{}/latest", Repository), output, 1u << 20, stop };
        if (stop.stop_requested() || !fetch(request).empty() || stop.stop_requested() || !output)
            throw std::runtime_error("Release check interrupted");
        const auto data = nlohmann::json::parse(output.view(), nullptr, false);
        if (!data.is_object() || data.at("draft").get<bool>() || data.at("prerelease").get<bool>() || !data.at("assets").is_array())
            throw std::runtime_error("Expected a published release");
        const auto tag = data.at("tag_name").get<std::string>();
        if (!tag.starts_with('v'))
            throw std::runtime_error("Invalid release tag");
        Release latest;
        latest.Version = tag.substr(1);
        if (Parse(latest.Version) <= Parse(target.Version))
            return std::nullopt;

        const auto file = Asset(target, latest.Version);
        if (file.empty())
            return latest;
        for (const auto& asset : data.at("assets"))
        {
            if (asset.value("name", "") != file || asset.value("state", "") != "uploaded")
                continue;
            if (!latest.File.empty())
                throw std::runtime_error("Duplicate runner asset");
            const auto size = asset.at("size").get<std::uint64_t>();
            const auto digest = asset.find("digest");
            const auto hash = digest != asset.end() && digest->is_string() ? Digest(digest->get_ref<const std::string&>()) : std::string{};
            if (size && size <= MaxDownload && !hash.empty())
            {
                latest.Size = size;
                latest.SHA256 = hash;
                latest.File = file;
            }
        }
        return latest;
    }

    void ReleaseClient::Download(const Release& release, std::ostream& destination, std::stop_token stop) const
    {
        Parse(release.Version);
        if (!release.Size || release.Size > MaxDownload || release.File.empty() || release.File.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != std::string::npos)
            throw std::runtime_error("Invalid release asset");
        platform::HTTPSRequest request = { "github.com", std::format("{}/download/v{}/{}", Repository, release.Version, release.File), destination, release.Size, stop };
        for (int hop = 0; hop < 4 && !stop.stop_requested(); ++hop)
        {
            const auto next = fetch(request);
            if (next.empty())
            {
                if (!request.Remaining && destination && !stop.stop_requested())
                    return;
                break;
            }
            if (request.Remaining != release.Size)
                break;
            Redirect(next, request);
        }
        throw std::runtime_error("Runner download interrupted");
    }
}
