#pragma once

#include <foundry/Export.hpp>
#include <foundry/platform/HTTPS.hpp>

#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

/// Updates to the runner installation, independent of individual mod subscriptions.
namespace foundry::updates
{
    /// Identifies exactly one native build of the running executable.
    struct Target
    {
        std::string Version;      ///< Installed runner version, independent of the runtime.
        std::string System;       ///< Platform key supplied by the launcher.
        std::string Architecture; ///< Architecture of the current process.
    };

    /// A newer public, stable release of bRunner and its matching installer.
    struct FOUNDRY_API Release
    {
        std::string Version;    ///< Canonical release version without the tag prefix.
        std::string File;       ///< Native archive or APK. Empty when only manual installation is possible.
        std::string SHA256;     ///< Expected lowercase digest published in GitHub's asset metadata.
        std::uint64_t Size = 0; ///< Exact file length to receive.

        /// @return Official page of the reviewed version.
        std::string GetPage() const;
    };

    /// Retrieves public releases without credentials or access to the mod catalogue.
    class FOUNDRY_API ReleaseClient
    {
    public:
        /// Sends one bounded request, returning an empty string on success or the next URL on a redirect.
        using Fetch = std::function<std::string(platform::HTTPSRequest&)>;

        /// @param transfer Optional transport for an offline release source.
        explicit ReleaseClient(Fetch transfer = {});

        /// Checks published metadata without downloading an asset.
        /// @param target Running platform and version.
        /// @param stop Stop on shutdown or cancellation.
        /// @return A newer stable version, or no value when up to date. Throws on malformed metadata.
        std::optional<Release> Check(const Target& target, std::stop_token stop) const;

        /// Streams the reviewed binary without following redirects to arbitrary hosts.
        /// @param release Previously reviewed asset.
        /// @param destination Private, newly created staging file.
        /// @param stop Cancellation signal.
        void Download(const Release& release, std::ostream& destination, std::stop_token stop) const;

    private:
        Fetch fetch; ///< Certificate-verified HTTPS transport by default.
    };
}
