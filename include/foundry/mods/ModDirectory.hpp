#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <ostream>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::mods
{
    /// Public file metadata. Historical files have no associated download action.
    struct PublishedFile
    {
        std::uint64_t ID = 0;   ///< File identifier within the provider.
        std::uint64_t Size = 0; ///< Compressed bytes.
        std::string Name;       ///< Display filename, never used as a path.
        std::string Version;    ///< Publisher's version label.
        std::string Date;       ///< Publication date in UTC, empty when unknown.
        std::string Platforms;  ///< Approved targets, empty when unreported.
        bool Compatible = true; ///< No published restriction excludes this host.
    };

    /// Long-form content shared by the directory and the card view.
    struct ModProfile
    {
        std::string Description; ///< Publisher's plain text with paragraph breaks.
        PublishedFile Active;    ///< Current publication for this platform.
    };

    /// Published revisions of the same mod, or the error returned by the service.
    struct ModHistory
    {
        std::vector<PublishedFile> Files; ///< Newest first.
        std::string Error;                ///< Empty for a successful query.
    };

    /// One public mod.io release. Expiring download URLs and API keys never enter the UI.
    struct ModRelease
    {
        std::uint64_t ID = 0;                      ///< Profile ID in the configured game.
        std::uint64_t File = 0;                    ///< Active file ID at review time.
        std::uint64_t Size = 0;                    ///< Compressed byte count.
        std::string UUID;                          ///< Locally trusted update identity, empty for new community mods.
        std::string Name;                          ///< Listing title.
        std::string Author;                        ///< Submitting account.
        std::string Version;                       ///< Published package version.
        std::string Summary;                       ///< Short plain text description.
        std::shared_ptr<const ModProfile> Details; ///< Profile associated with this exact release.
    };

    /// Public read-only mod.io catalogue and verified download selection.
    ///
    /// @note All requests run on a worker. A player must explicitly request each binary.
    class FOUNDRY_API ModDirectory
    {
    public:
        /// Streams a GET into a bounded sink. Throws on transport, budget or cancellation failure.
        using Fetch = std::function<void(std::string, std::ostream&, std::uint64_t, std::stop_token)>;

        /// Reads the local connection settings, falling back to the packaged public configuration.
        ///
        /// @param mods Active mods folder.
        /// @param assets Runtime assets directory.
        /// @param transfer Optional test transport.
        /// @return Configured catalogue or an exception for missing or invalid settings.
        static ModDirectory Open(const std::filesystem::path& mods, const runner::package::Path& assets, Fetch transfer = {});

        /// Visits the public pages in stable order.
        ///
        /// @param stop Cancellation of outstanding network work.
        /// @return Published, downloadable releases, throwing on a partial response.
        std::vector<ModRelease> Browse(std::stop_token stop) const;

        /// Lists public file metadata without retaining download URLs.
        ///
        /// @param profile Mod profile selected by the player.
        /// @param stop Cancellation of outstanding requests.
        /// @return Published revisions, newest first.
        std::vector<PublishedFile> Files(std::uint64_t profile, std::stop_token stop) const;

        /// Refreshes the file URL and streams the exact reviewed release.
        ///
        /// @param release Profile and file chosen in the browser.
        /// @param output Temporary archive.
        /// @param stop Cancellation of outstanding network work.
        void Download(const ModRelease& release, std::ostream& output, std::stop_token stop) const;

        /// Checks both sides of a trusted profile binding, including first-time installations.
        ///
        /// @param profile Numeric mod.io profile.
        /// @param uuid Normalized package manifest UUID.
        /// @return True for a matching binding or a wholly unbound pair.
        bool Accepts(std::uint64_t profile, std::string_view uuid) const noexcept;

        /// Checks the complete URL before any network request, including redirected ones.
        ///
        /// @param url Absolute URL.
        /// @return True only for HTTPS on mod.io service and content hosts.
        static bool IsAllowed(std::string_view url);

    private:
        /// Public game identifier.
        std::uint64_t game = 0;
        std::string endpoint;                                       ///< Game-scoped API base.
        std::string key;                                            ///< Public read-only key, never printed or sent to file hosts.
        std::vector<std::pair<std::uint64_t, std::string>> sources; ///< Local profile to manifest trust bindings.
        Fetch fetch;                                                ///< Transport for this operation.
    };
}
