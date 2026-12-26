#pragma once

#include <foundry/Export.hpp>

#include <filesystem>

namespace foundry::updates
{
    /// An exclusive staging area on the installation volume or in the app cache.
    class FOUNDRY_API Workspace
    {
    public:
        /// @param parent Destination directory. Existing workspaces are never adopted.
        explicit Workspace(const std::filesystem::path& parent);
        /// Removes owned staging files unless recovery or a platform handoff needs them.
        ~Workspace();
        /// Only the creator may dispose of this transaction.
        Workspace(const Workspace&) = delete;
        /// Ownership cannot be transferred by assignment.
        Workspace& operator=(const Workspace&) = delete;

        /// @return Exclusive staging root.
        const std::filesystem::path& GetDirectory() const noexcept;
        /// Removes backups too after a successful commit.
        void Complete() noexcept;
        /// Leaves all files for another process to finish installing.
        void HandOff() noexcept;

    private:
        std::filesystem::path directory; ///< Private update area, separate from all user content.
        bool completed = false;          ///< An existing backup is no longer needed.
        bool transferred = false;        ///< The successor now owns cleanup.
    };
}
