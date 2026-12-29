#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModDirectory.hpp>
#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace foundry::mods
{
    /// Stages a .bmod ZIP containing mod.json and the host library, or a .bpack ZIP of .bmods. Accepted packages
    /// are installed as the original archives. Equal or older versions are skipped. Mods that would stop loading
    /// after an update are disabled. A pack can include the matching runtime. It is checked as
    /// the dependency provider for the next launch and never appears in its own mod list.
    ///
    /// @note Reports package errors with a player-facing std::runtime_error. Destruction removes the temporary
    ///       folder.
    class FOUNDRY_API PackageImport
    {
    public:
        /// Reads and validates a package and computes its effects before installation.
        ///
        /// @note May run on a worker with a stable snapshot of the catalog inputs.
        /// @param file Selected .bmod or .bpack file.
        /// @param mods Installation root used for staging and the committed archive.
        /// @param runtime Runtime identity for discovery and dependency checks.
        /// @param preferences Snapshot of the user's current choices.
        /// @return A staging session, throwing for unsupported, empty, invalid or incompatible packages.
        static std::unique_ptr<PackageImport> Prepare(const std::filesystem::path& file, const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences);

        /// Downloads a single native package into private staging and forces a second review.
        ///
        /// @param directory Service that supplied the listing.
        /// @param release Reviewed profile and exact file revision.
        /// @param mods Installation root.
        /// @param runtime Active dependency provider.
        /// @param preferences Snapshot of current choices.
        /// @param stop Runtime shutdown.
        /// @return Staged changes, throwing on identity, download or package errors.
        static std::unique_ptr<PackageImport> PrepareOnline(const ModDirectory& directory, const ModRelease& release, const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences, std::stop_token stop);

        /// Removes all remaining staged files.
        ~PackageImport();
        /// Keeps the temporary directory and commit decision with one session.
        PackageImport(const PackageImport&) = delete;
        /// Keeps the temporary directory and commit decision with one session.
        PackageImport& operator=(const PackageImport&) = delete;

        /// Checks whether the player must approve the changes.
        ///
        /// @return True for replacements or a pack with changes.
        bool NeedsConfirmation() const noexcept
        {
            return confirm;
        }

        /// Lists installations, version changes and resulting disablements.
        ///
        /// @return Lines owned by the session, recomputed on commit.
        const std::vector<std::string>& GetSummary() const noexcept
        {
            return summary;
        }

        /// @return Runtime installed by this transaction, empty before commit or for other mods.
        std::string_view GetRuntimeUpdate() const noexcept
        {
            if (committed)
                for (const auto& item : items)
                    if (item.IsRuntime)
                        return item.VersionText;
            return {};
        }

        /// Rechecks installed versions and the preview, then installs and saves choices. Throws on conflicts or
        /// write failures and attempts to move installed files back on failure.
        ///
        /// @param preferences Current preferences, replaced by accepted choices on success.
        /// @return Number of selected versions, zero for no changes or a repeated successful commit.
        std::uint32_t Commit(ModPreferences& preferences);

    private:
        /// Creates a private staging directory under the installation root.
        ///
        /// @param modsFolder Destination containing user mods.
        /// @param ownManifest Runtime manifest copied for later comparisons.
        PackageImport(const std::filesystem::path& modsFolder, const Manifest& ownManifest);
        /// Validates one mod's identity and library, skipping versions that would not upgrade it.
        ///
        /// @param folder Read-only mod root inside the staged archive.
        void Inspect(const runner::package::Path& folder);
        /// Checks the full archive and computes a destination without changing installed files.
        /// @param name Selected filename, used to identify packs in the mods folder.
        void Review(const std::filesystem::path& name);
        /// Rebuilds the preview and proposed choices, rejecting conflicts with always-active packages.
        ///
        /// @param preferences Preferences against which to plan changes.
        void Compare(const ModPreferences& preferences);

        std::filesystem::path mods;                  ///< Destination root shared by staging and installation.
        std::filesystem::path stage;                 ///< Session directory removed on destruction.
        Manifest runtime;                            ///< Copy of the dependency provider's manifest.
        Manifest latest;                             ///< Newest installed runtime when the preview was built, including pending updates.
        std::vector<Manifest> items;                 ///< Changes proposed for this import, excluding already selected versions.
        std::vector<std::string> summary;            ///< Player-facing lines describing the proposed changes.
        std::map<std::string, InstalledMod> current; ///< Installations selected when preparation began.
        ModPreferences chosen;                       ///< Preferences to write if the player accepts the preview.
        std::set<std::string> uuids;                 ///< Identities already encountered in the package.
        std::set<std::string> ids;                   ///< Nonempty mod names used to detect duplicate identities.
        std::filesystem::path staged;                ///< Complete private copy reviewed before publication.
        std::filesystem::path target;                ///< One final filename, including for a multi-mod pack.
        bool confirm = false;                        ///< Whether the changes require explicit acceptance.
        bool committed = false;                      ///< Prevents installing the same staged changes twice.
    };
}
