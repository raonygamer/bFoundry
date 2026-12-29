#include "../network/IdentityFile.hpp"

#include <windows.h>

namespace foundry::network::detail
{
    std::optional<std::size_t> ReadIdentity(const std::filesystem::path& file, std::span<std::uint8_t> buffer)
    {
        const auto handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
        {
            if (GetLastError() == ERROR_FILE_NOT_FOUND)
                return 0;
            return {};
        }
        BY_HANDLE_FILE_INFORMATION info = {};
        DWORD count = 0;
        const bool valid = GetFileType(handle) == FILE_TYPE_DISK && GetFileInformationByHandle(handle, &info) &&
                           !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
                           !info.nFileSizeHigh && info.nFileSizeLow && info.nFileSizeLow <= buffer.size() &&
                           ReadFile(handle, buffer.data(), info.nFileSizeLow, &count, nullptr) && count == info.nFileSizeLow;
        CloseHandle(handle);
        if (!valid)
            return {};
        return count;
    }

    bool WriteIdentity(const std::filesystem::path& file, std::span<const std::uint8_t> bytes)
    {
        const auto handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return false;
        DWORD written = 0;
        const bool success = WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                             written == bytes.size() && FlushFileBuffers(handle);
        CloseHandle(handle);
        if (!success)
            DeleteFileW(file.c_str());
        return success;
    }
}
