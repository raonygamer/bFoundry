#include <foundry/mods/ZIPReader.hpp>

#include <miniz.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace foundry::mods
{
    namespace
    {
        /// Checks a path component against Windows device names on every host.
        ///
        /// @param name Single filename component from a portable package.
        /// @return True for reserved names even with an extension.
        bool IsReserved(std::string name)
        {
            name.resize(std::min(name.find('.'), name.size()));
            while (!name.empty() && name.back() == ' ')
            {
                name.pop_back();
            }
            std::ranges::transform(name, name.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::toupper(c));
            });
            if (name == "CON" || name == "AUX" || name == "PRN" || name == "NUL" || name == "CONIN$" || name == "CONOUT$")
            {
                return true;
            }
            if (!name.starts_with("COM") && !name.starts_with("LPT"))
            {
                return false;
            }
            const std::string suffix = name.substr(3);
            return (suffix.size() == 1 && std::isdigit(static_cast<unsigned char>(suffix[0]))) || suffix == "\xc2\xb9" || suffix == "\xc2\xb2" || suffix == "\xc2\xb3";
        }

        /// Appends a sequential decompressed chunk, ignoring the callback offset.
        ///
        /// @param file Output file stream supplied to the extractor.
        /// @param buffer Borrowed bytes for this callback.
        /// @param size Chunk size in bytes.
        /// @return Bytes written or zero on stream failure.
        std::size_t Write(void* file, std::uint64_t, const void* buffer, std::size_t size)
        {
            auto& output = *static_cast<std::ofstream*>(file);
            output.write(static_cast<const char*>(buffer), static_cast<std::streamsize>(size));
            return output ? size : 0;
        }
    }

    /// Native ZIP state hidden from mod headers.
    struct ZIPReader::Archive
    {
        mz_zip_archive ZIP = {}; ///< Decoder bound to the owning reader through its read callback.
    };

    ZIPReader::ZIPReader(const std::filesystem::path& archivePath) :
        file(archivePath, std::ios::binary),
        archive(std::make_unique<Archive>())
    {
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(archivePath, error);
#ifdef __ANDROID__
        // The picker stages non-seekable documents in this private cache.
        // An open descriptor keeps the bytes alive until miniz finishes.
        if (const char* cache = std::getenv("BRUNNER_PICKED_ARCHIVES"); cache && *cache && archivePath.parent_path() == cache && archivePath.filename().string().starts_with("selected-"))
        {
            std::error_code ignored;
            std::filesystem::remove(archivePath, ignored);
        }
#endif
        archive->ZIP.m_pRead = &ZIPReader::Read;
        archive->ZIP.m_pIO_opaque = this;
        if (!file || error || !mz_zip_reader_init(&archive->ZIP, size, 0))
        {
            throw std::runtime_error("Cannot read ZIP archive");
        }
    }

    ZIPReader::~ZIPReader()
    {
        mz_zip_reader_end(&archive->ZIP);
    }

    std::size_t ZIPReader::Read(void* reader, std::uint64_t offset, void* buffer, std::size_t size)
    {
        std::ifstream& file = static_cast<ZIPReader*>(reader)->file;
        file.clear();
        file.seekg(static_cast<std::streamoff>(offset));
        file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
        return static_cast<std::size_t>(file.gcount());
    }

    std::uint32_t ZIPReader::GetCount() const noexcept
    {
        return archive->ZIP.m_total_files;
    }

    bool ZIPReader::IsDirectory(std::uint32_t index)
    {
        return mz_zip_reader_is_file_a_directory(&archive->ZIP, index);
    }

    std::filesystem::path ZIPReader::Path(std::uint32_t index)
    {
        const mz_uint size = mz_zip_reader_get_filename(&archive->ZIP, index, nullptr, 0);
        if (size < 2 || size > 32768)
        {
            throw std::runtime_error("Invalid archive path");
        }
        std::string name(size, '\0');
        mz_zip_reader_get_filename(&archive->ZIP, index, name.data(), size);
        name.pop_back();
        std::ranges::replace(name, '\\', '/');
        if (IsDirectory(index) && name.ends_with('/'))
        {
            name.pop_back();
        }
        const std::filesystem::path path(std::u8string(name.begin(), name.end()));
        const bool unsafe = path.empty() || path.has_root_path() || name.find_first_of(":*?\"<>|") != std::string::npos || std::ranges::any_of(name, [](unsigned char c)
        {
            return c < 32;
        });
        if (unsafe)
        {
            throw std::runtime_error("Invalid archive path");
        }
        for (const std::filesystem::path& component : path)
        {
            const std::u8string part = component.u8string();
            if (part.empty() || part == u8".." || part.back() == u8'.' || part.back() == u8' ' || IsReserved(std::string(part.begin(), part.end())))
            {
                throw std::runtime_error("Invalid archive path");
            }
        }
        return path;
    }

    void ZIPReader::Extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining)
    {
        mz_zip_archive_file_stat stat = {};
        if (!mz_zip_reader_file_stat(&archive->ZIP, index, &stat) || stat.m_uncomp_size > remaining || !mz_zip_reader_is_file_supported(&archive->ZIP, index))
        {
            throw std::runtime_error("Unsupported archive entry or package too large");
        }
        remaining -= stat.m_uncomp_size;
        std::filesystem::create_directories(target.parent_path());
        if (std::filesystem::exists(target))
        {
            throw std::runtime_error("Duplicate package file");
        }
        std::ofstream output(target, std::ios::binary);
        if (!output || !mz_zip_reader_extract_to_callback(&archive->ZIP, index, Write, &output, 0) || !output.flush())
        {
            throw std::runtime_error("Cannot extract package file");
        }
    }
}
