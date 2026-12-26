#pragma once

#include <foundry/updates/Release.hpp>
#include <runner/package/Path.hpp>

#include <atomic>
#include <filesystem>
#include <mutex>
#include <thread>

namespace runner
{
    struct Launch;
}

namespace foundry::updates
{
    /// Resources belonging to this runner, detached from the title and its UI.
    struct FOUNDRY_API Installation
    {
        Target Build;                     ///< Runner version and native target.
        std::filesystem::path Executable; ///< Absolute bootstrap filename on desktop.
        std::filesystem::path Mods;       ///< Selected mods folder. Nonstandard layouts update manually.
        runner::package::Path Runtime;    ///< Active bFoundry package, for private libraries.

        /// @param launch Context supplied to the selected runtime.
        /// @return Values needed by the background worker after startup.
        static Installation From(const runner::Launch& launch);
    };

    /// A single worker owns the transfer and the installation transaction.
    enum class Phase
    {
        Idle,         ///< No check requested.
        Checking,     ///< Fetching stable release metadata only.
        Current,      ///< Already on the latest stable release or newer.
        Available,    ///< Awaiting an explicit installation request.
        Downloading,  ///< Streaming a bounded asset to private staging.
        Verifying,    ///< Checking the digest and package layout.
        Installing,   ///< Committing the replacement. Cannot be cancelled.
        Restart,      ///< The event thread can restart the replaced executable.
        Exit,         ///< The staged Windows build is waiting for the old process to exit.
        Confirmation, ///< The Android package installer owns the confirmation prompt.
        Permission,   ///< Android opened the per-app install permission screen.
        Failed,       ///< No change was committed. Manual recovery or retry is available.
    };

    /// Manages runner updates independently of mod installation.
    /// @note Check, Install and Cancel are called on the title thread. No worker
    /// ever owns a scene, writes preferences or calls into guest memory.
    class FOUNDRY_API UpdateService
    {
    public:
        /// @param installation Executable and related runtime directories.
        /// @param client Source of version metadata and the reviewed package.
        explicit UpdateService(Installation installation, ReleaseClient client = ReleaseClient{});

        /// Cancels pending transfers and joins the sole worker before module unload.
        ~UpdateService();

        /// @return Current job state without blocking the title thread on network I/O.
        Phase GetPhase() const noexcept;
        /// @return Stable download progress in [0,1].
        float GetProgress() const noexcept;
        /// @return Most recent reviewed release. Empty if none has been found.
        std::optional<Release> GetRelease() const;
        /// @return Installed runner version.
        std::string_view GetVersion() const noexcept;

        /// Starts one asynchronous check, ignoring additional requests while busy.
        void Check();
        /// Starts downloading only a release returned by Check, after the user agrees.
        void Install();
        /// Requests cancellation before the commit boundary.
        void Cancel() noexcept;

    private:
        /// Runs a user-confirmed installation on the service thread.
        /// @param release Immutable release reviewed by the user.
        /// @param stop Stop request for cancellable operations.
        void Transfer(const Release& release, std::stop_token stop);
        /// Starts the final, non-cancellable phase unless cancellation won the race.
        /// @param stop Worker cancellation token.
        void Commit(std::stop_token stop);

        Installation location;                   ///< Installation selected at boot.
        ReleaseClient releases;                  ///< Bounded HTTPS requests for this repository only.
        std::atomic<Phase> phase = Phase::Idle;  ///< Published after each complete transition.
        std::atomic<std::uint64_t> received = 0; ///< Bytes streamed so far.
        std::atomic<std::uint64_t> size = 0;     ///< Expected bytes in the current transfer.
        mutable std::mutex mutex;                ///< Guards the offer and the cancellation boundary.
        std::optional<Release> offer;            ///< Latest stable build offered to the user.
        std::jthread worker;                     ///< Destroyed before every resource it accesses.
    };
}
