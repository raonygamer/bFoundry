#pragma once

#include <foundry/Export.hpp>

#include <runner/package/Path.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace foundry::mods
{
    /// An indexed view of a writable preset import. Package paths share bRunner's validation and streams.
    class FOUNDRY_API ZIPReader
    {
    public:
        /// Opens a ZIP file and reads its directory. Throws std::runtime_error on failure.
        ///
        /// @param archivePath Archive to keep open during extraction.
        explicit ZIPReader(const std::filesystem::path& archivePath);

        /// Measures the entry index range.
        ///
        /// @return Number of entries including folders.
        std::uint32_t GetCount() const noexcept;
        /// Returns a portable name validated while mounting the archive.
        ///
        /// @param index Zero-based archive entry.
        /// @return Normalized entry path without a folder's trailing separator.
        std::filesystem::path Path(std::uint32_t index) const;
        /// Distinguishes folder markers from files.
        ///
        /// @param index Zero-based archive entry.
        /// @return True for a directory entry.
        bool IsDirectory(std::uint32_t index) const;
        /// Writes an entry to a new file. Throws if unsupported, over budget, already present or unreadable.
        ///
        /// @note The size is charged before writing, even if a later file operation fails.
        /// @param index Zero-based archive entry.
        /// @param target New destination under the chosen extraction directory.
        /// @param remaining Uncompressed bytes still allowed across this import.
        void Extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining) const;

    private:
        std::vector<runner::package::Path> entries; ///< Mounted entries, including implicit folders.
    };
}
