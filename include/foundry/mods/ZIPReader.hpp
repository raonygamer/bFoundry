#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>

namespace foundry::mods
{
    /// A ZIP archive's entries, as a package's: their paths checked to stay inside the folder they are extracted
    /// to, on any system. Throws std::runtime_error where it cannot read.
    class FOUNDRY_API ZIPReader
    {
    public:
        /// Opens a ZIP file and reads its directory. Throws std::runtime_error on failure.
        ///
        /// @param archivePath Archive to keep open during extraction.
        explicit ZIPReader(const std::filesystem::path& archivePath);
        /// Releases the archive state before closing its input stream.
        ~ZIPReader();
        /// Keeps the archive read callback attached to its original stream.
        ZIPReader(const ZIPReader&) = delete;
        /// Keeps the archive read callback attached to its original stream.
        ZIPReader& operator=(const ZIPReader&) = delete;

        /// Measures the entry index range.
        ///
        /// @return Number of entries including folders.
        std::uint32_t GetCount() const noexcept;
        /// Validates a portable relative name, rejecting malformed paths and reserved devices with
        /// std::runtime_error.
        ///
        /// @param index Zero-based archive entry.
        /// @return Normalized entry path without a folder's trailing separator.
        std::filesystem::path Path(std::uint32_t index);
        /// Distinguishes folder markers from files.
        ///
        /// @param index Zero-based archive entry.
        /// @return True for a directory entry.
        bool IsDirectory(std::uint32_t index);
        /// Writes an entry to a new file. Throws if unsupported, over budget, already present or unreadable.
        ///
        /// @note The size is charged before writing, even if a later file operation fails.
        /// @param index Zero-based archive entry.
        /// @param target New destination under the chosen extraction directory.
        /// @param remaining Uncompressed bytes still allowed across this import.
        void Extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining);

    private:
        /// Supplies random access to the archive reader.
        ///
        /// @param reader Owning ZIPReader passed as the archive callback context.
        /// @param offset Byte position from the beginning of the file.
        /// @param buffer Storage for at least @p size bytes.
        /// @param size Requested byte count.
        /// @return Bytes actually read, possibly short on error or end of file.
        static std::size_t Read(void* reader, std::uint64_t offset, void* buffer, std::size_t size);

        /// Opaque archive state keeping miniz details out of the public interface.
        struct Archive;

        std::ifstream file;               ///< Seekable binary input shared by the archive callbacks.
        std::unique_ptr<Archive> archive; ///< Private decoder state bound to this reader.
    };
}
