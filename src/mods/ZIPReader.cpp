#include <foundry/mods/ZIPReader.hpp>

#include <miniz.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

namespace foundry::mods
{
    namespace
    {
        // Names Windows keeps for devices, which no package may hold, whatever system it is
        // extracted on, as mods are shared between them.
        bool reserved(std::string name)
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

        std::size_t write(void* file, std::uint64_t, const void* buffer, std::size_t size)
        {
            auto& output = *static_cast<std::ofstream*>(file);
            output.write(static_cast<const char*>(buffer), static_cast<std::streamsize>(size));
            return output ? size : 0;
        }
    }

    struct ZIPReader::Archive
    {
        mz_zip_archive ZIP = {};
    };

    ZIPReader::ZIPReader(const std::filesystem::path& file) :
        m_File(file, std::ios::binary),
        m_Archive(std::make_unique<Archive>())
    {
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(file, error);
        m_Archive->ZIP.m_pRead = &ZIPReader::read;
        m_Archive->ZIP.m_pIO_opaque = this;
        if (!m_File || error || !mz_zip_reader_init(&m_Archive->ZIP, size, 0))
        {
            throw std::runtime_error("Cannot read ZIP archive");
        }
    }

    ZIPReader::~ZIPReader()
    {
        mz_zip_reader_end(&m_Archive->ZIP);
    }

    std::size_t ZIPReader::read(void* reader, std::uint64_t offset, void* buffer, std::size_t size)
    {
        std::ifstream& file = static_cast<ZIPReader*>(reader)->m_File;
        file.clear();
        file.seekg(static_cast<std::streamoff>(offset));
        file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
        return static_cast<std::size_t>(file.gcount());
    }

    std::uint32_t ZIPReader::count() const noexcept
    {
        return m_Archive->ZIP.m_total_files;
    }

    bool ZIPReader::directory(std::uint32_t index)
    {
        return mz_zip_reader_is_file_a_directory(&m_Archive->ZIP, index);
    }

    std::filesystem::path ZIPReader::path(std::uint32_t index)
    {
        const mz_uint size = mz_zip_reader_get_filename(&m_Archive->ZIP, index, nullptr, 0);
        if (size < 2 || size > 32768)
        {
            throw std::runtime_error("Invalid archive path");
        }
        std::string name(size, '\0');
        mz_zip_reader_get_filename(&m_Archive->ZIP, index, name.data(), size);
        name.pop_back();
        std::ranges::replace(name, '\\', '/');
        if (directory(index) && name.ends_with('/'))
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
            if (part.empty() || part == u8".." || part.back() == u8'.' || part.back() == u8' ' || reserved(std::string(part.begin(), part.end())))
            {
                throw std::runtime_error("Invalid archive path");
            }
        }
        return path;
    }

    void ZIPReader::extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining)
    {
        mz_zip_archive_file_stat stat = {};
        if (!mz_zip_reader_file_stat(&m_Archive->ZIP, index, &stat) || stat.m_uncomp_size > remaining || !mz_zip_reader_is_file_supported(&m_Archive->ZIP, index))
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
        if (!output || !mz_zip_reader_extract_to_callback(&m_Archive->ZIP, index, write, &output, 0) || !output.flush())
        {
            throw std::runtime_error("Cannot extract package file");
        }
    }
}
