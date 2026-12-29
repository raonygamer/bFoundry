#include "../network/IdentityFile.hpp"

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace foundry::network::detail
{
    std::optional<std::size_t> ReadIdentity(const std::filesystem::path& file, std::span<std::uint8_t> buffer)
    {
        const int fd = open(file.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0)
        {
            if (errno == ENOENT)
                return 0;
            return {};
        }
        struct stat info = {};
        const bool safe = !fstat(fd, &info) && S_ISREG(info.st_mode) && !(info.st_mode & 0077) && info.st_uid == geteuid() &&
                          info.st_size > 0 && static_cast<std::uint64_t>(info.st_size) <= buffer.size();
        const auto length = safe ? read(fd, buffer.data(), buffer.size()) : -1;
        close(fd);
        if (length <= 0 || length != info.st_size)
            return {};
        return static_cast<std::size_t>(length);
    }

    bool WriteIdentity(const std::filesystem::path& file, std::span<const std::uint8_t> bytes)
    {
        const int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (fd < 0)
            return false;
        const bool written = write(fd, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size()) && !fsync(fd);
        if (!close(fd) && written)
            return true;
        unlink(file.c_str());
        return false;
    }
}
