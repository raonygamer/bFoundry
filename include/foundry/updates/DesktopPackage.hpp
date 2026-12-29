#pragma once

#include <foundry/Export.hpp>
#include <runner/package/Path.hpp>

#include <filesystem>
#include <functional>
#include <stop_token>
#include <vector>

namespace foundry::updates
{
    /// A verified desktop distribution with exactly one bundled runtime.
    /// Only files owned by the release may be published. A replacement never
    /// adopts an entire mods folder or a player's profile.
    class FOUNDRY_API DesktopPackage
    {
    public:
        /// Opens and checks the installation layout without modifying the destination.
        /// @param download Runner ZIP whose SHA-256 was checked against the selected release.
        explicit DesktopPackage(const std::filesystem::path& download);

        /// Copies one complete build into a new private directory on the destination volume.
        /// @param destination Nonexistent subdirectory of the update workspace.
        /// @param stop Cancellation before committing the replacement.
        void Stage(const std::filesystem::path& destination, std::stop_token stop) const;

        /// Publishes staged files with the executable last. Restores the previous files
        /// if a replacement fails. A nonempty backup after failure must be preserved.
        /// @param source Directory produced by Stage.
        /// @param root Real installation containing the previous executable.
        /// @param backup Nonexistent rollback directory on the same filesystem.
        /// @param start Optional handoff performed while rollback is still available.
        void Publish(const std::filesystem::path& source, const std::filesystem::path& root, const std::filesystem::path& backup, const std::function<void()>& start = {}) const;

    private:
        /// Collects regular files from one approved subtree of an archive.
        /// @param directory Package folder containing only distribution data.
        void AddTree(const runner::package::Path& directory);

        std::vector<runner::package::Path> files; ///< Archive entries in commit order.
    };
}
