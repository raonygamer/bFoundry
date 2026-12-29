#include <foundry/mods/ZIPReader.hpp>

#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace foundry::mods
{
    ZIPReader::ZIPReader(const std::filesystem::path& archivePath)
    {
        entries = runner::package::Path(archivePath).OpenArchive(64ull << 30).GetChildren();
#ifdef __ANDROID__
        // The open archive owns the bytes of the system picker's temporary copy.
        if (const char* cache = std::getenv("BRUNNER_PICKED_ARCHIVES"); cache && *cache && archivePath.parent_path() == cache && archivePath.filename().string().starts_with("selected-"))
        {
            std::error_code ignored;
            std::filesystem::remove(archivePath, ignored);
        }
#endif
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].IsDirectory())
            {
                for (auto& entry : entries[i].GetChildren())
                    entries.push_back(std::move(entry));
            }
        }
    }

    std::uint32_t ZIPReader::GetCount() const noexcept
    {
        return static_cast<std::uint32_t>(entries.size());
    }

    bool ZIPReader::IsDirectory(std::uint32_t index) const
    {
        return entries.at(index).IsDirectory();
    }

    std::filesystem::path ZIPReader::Path(std::uint32_t index) const
    {
        return entries.at(index).GetPath();
    }

    void ZIPReader::Extract(std::uint32_t index, const std::filesystem::path& target, std::uint64_t& remaining) const
    {
        const auto& file = entries.at(index);
        const auto size = file.GetSize();
        if (!file.IsFile() || size > remaining)
            throw std::runtime_error("Unsupported archive entry or package too large");
        remaining -= size;
        std::filesystem::create_directories(target.parent_path());
        file.CopyTo(target);
    }
}
