#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <foundry/mods/PackageImport.hpp>

#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

/// Host platform services available to runtime features.
namespace foundry::host::platform
{
    class Window;
}

namespace foundry::mods
{
    class ModManager;

    /// Imports packages chosen in the system file dialog. A worker stages the files before the title installs
    /// them or asks for confirmation of replacements and packs.
    ///
    /// @note Use on the title thread. The dialog callback may run on any thread and outlive the importer.
    class FOUNDRY_API ModImports
    {
    public:
        /// Connects the package picker to the active catalog.
        ///
        /// @param modManager Mod manager that outlives the importer.
        /// @param dialogWindow Borrowed window, or null to disable the picker.
        ModImports(ModManager& modManager, foundry::host::platform::Window* dialogWindow);
        /// Waits for active staging to finish and releases unaccepted packages.
        ~ModImports();
        /// Keeps one owner for pending dialogs and imports.
        ModImports(const ModImports&) = delete;
        /// Keeps one owner for pending dialogs and imports.
        ModImports& operator=(const ModImports&) = delete;

        /// Sets the packaged fallback location for online service configuration.
        ///
        /// @param folder Runtime assets directory.
        void SetAssets(runner::package::Path folder);

        /// Starts a background catalogue refresh, coalescing overlapping requests.
        void RefreshDirectory();
        /// Publishes a completed listing without waiting for network I/O.
        ///
        /// @return True if a new listing or error is available.
        bool PollDirectory();
        /// @return Last successful release list, valid until the next refresh.
        const std::vector<ModRelease>& GetReleases() const noexcept;
        /// @return Connection status, empty once the listing has loaded.
        const std::string& GetDirectoryStatus() const noexcept;

        /// @return Installed runtime version waiting for a restart, empty if unchanged.
        std::string_view GetRuntimeUpdate() const noexcept
        {
            return shared->RuntimeUpdate;
        }

        /// Starts or polls the file history for the open profile. Only one request runs at a time.
        ///
        /// @param profile Selected profile from the current directory.
        /// @return Null while loading. A result is borrowed until changing profiles or refreshing.
        const ModHistory* PollFiles(std::uint64_t profile);

        /// Starts a reviewed download using the active catalogue.
        ///
        /// @param id Numeric mod.io profile ID.
        /// @return Whether this request acquired the importer.
        bool Download(std::uint64_t id);

        /// Shows the file dialog, unless a package is being read or waits for the player.
        void Choose();

        /// Checks the worker without waiting and offers completed packages.
        ///
        /// @return A progress, success or failure message, an empty string to clear the status, or no value
        ///         without news.
        std::optional<std::string> Poll();

        /// Copies the changes awaiting a decision.
        ///
        /// @return Summary lines or an empty list if no package is pending.
        std::vector<std::string> GetPreview() const;

        /// Consumes the pending package, installing it only on acceptance.
        ///
        /// @param accept Whether to install the staged changes.
        /// @return Result or failure message, empty on rejection or without a pending package.
        std::string Finish(bool accept);

    private:
        /// A single catalogue snapshot and the connection that provided its identities.
        struct Online
        {
            ModDirectory Directory;           ///< Configured service.
            std::vector<ModRelease> Releases; ///< Public active files.
        };

        /// What the dialog's callback, on any thread, shares with the imports, which may be gone by then.
        struct Shared
        {
            runner::package::Path Assets;                        ///< Public configuration fallback.
            std::stop_source Stop;                               ///< Cancels network reads on runtime shutdown.
            std::stop_source FileStop;                           ///< Cancel a superseded files request.
            std::future<ModHistory> Files;                       ///< At most one metadata worker.
            std::uint64_t Profile = 0;                           ///< Owner of the file request or cached result.
            std::optional<ModHistory> History;                   ///< Most recently inspected file list.
            std::future<Online> Listing;                         ///< Background request owned by the runtime across page changes.
            std::optional<Online> Catalog;                       ///< Last successfully fetched catalogue.
            std::string RuntimeUpdate;                           ///< Installed runtime for the next launch.
            std::string Status;                                  ///< Listing error or progress.
            std::mutex Mutex;                                    ///< Guards dialog state and transfers between callback and title thread.
            std::future<std::unique_ptr<PackageImport>> Reading; ///< Background preparation result consumed by Poll.
            std::unique_ptr<PackageImport> Pending;              ///< Staged import retained for confirmation.
            std::string Message;                                 ///< One-shot progress message for Poll.
            bool Choosing = false;                               ///< Whether a file dialog is already open.
        };

        /// Installs a prepared package or retains it for review. Throws if another confirmation is pending.
        ///
        /// @param package Ownership of the completed staging session.
        /// @return Number installed or zero while awaiting confirmation.
        std::uint32_t Offer(std::unique_ptr<PackageImport> package);
        /// Installs against current preferences and refreshes discovery on change.
        ///
        /// @param package Prepared import being accepted.
        /// @return Number of packages selected or installed, propagating installation errors.
        std::uint32_t Commit(PackageImport& package);

        ModManager& manager;                     ///< Provides the current package set and receives installation changes.
        foundry::host::platform::Window* window; ///< Optional host for the system file dialog.
        /// State reached through a weak reference by late dialog callbacks.
        std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    };
}
