#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>

namespace foundry::mods
{
    // A ZIP archive's entries, as a package's: their paths checked to stay inside the folder
    // they are extracted to, on any system. Throws std::runtime_error where it cannot read.
    class FOUNDRY_API ZIPReader
    {
    public:
        explicit ZIPReader(const std::filesystem::path& file);
        ~ZIPReader();
        ZIPReader(const ZIPReader&) = delete;
        ZIPReader& operator=(const ZIPReader&) = delete;

        std::uint32_t count() const noexcept;
        // The entry's path, relative, without a folder's trailing separator.
        std::filesystem::path path(std::uint32_t index);
        bool directory(std::uint32_t index);
        // Writes the entry to target, a new file, taking its size from remaining, which it
        // must not exceed.
        void extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining);

    private:
        static std::size_t read(void* reader, std::uint64_t offset, void* buffer, std::size_t size);

        // miniz's archive, which mods need not see.
        struct Archive;

        std::ifstream m_File;
        std::unique_ptr<Archive> m_Archive;
    };
}
