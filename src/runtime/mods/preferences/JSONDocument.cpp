#include "JSONDocument.hpp"
#include <cwctype>
#include <fstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace mods
{
    namespace
    {
        namespace fs = std::filesystem;

        // Serialize read/modify/replace across game instances. Readers can use either complete revision.
        class WriteLock
        {
        public:
            explicit WriteLock(const fs::path& path)
            {
#ifdef _WIN32
                const auto key = fs::weakly_canonical(path).generic_wstring();
                std::uint64_t hash = 14695981039346656037ull;
                for (wchar_t ch : key)
                    hash = (hash ^ static_cast<std::uint16_t>(std::towlower(ch))) * 1099511628211ull;
                const auto name = L"Local\\BlackoutPreferences-" + std::to_wstring(hash);
                m_Handle = CreateMutexW(nullptr, FALSE, name.c_str());
                if (m_Handle)
                {
                    const auto result = WaitForSingleObject(m_Handle, INFINITE);
                    m_Locked = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
                }
#else
                m_Directory = open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
                m_Locked = m_Directory >= 0 && flock(m_Directory, LOCK_EX) == 0;
#endif
            }

            WriteLock(const WriteLock&) = delete;
            WriteLock& operator=(const WriteLock&) = delete;

            ~WriteLock()
            {
#ifdef _WIN32
                if (m_Locked)
                    ReleaseMutex(m_Handle);
                if (m_Handle)
                    CloseHandle(m_Handle);
#else
                if (m_Directory >= 0)
                    close(m_Directory);
#endif
            }

            explicit operator bool() const
            {
                return m_Locked;
            }

        private:
            bool m_Locked{};
#ifdef _WIN32
            HANDLE m_Handle{};
#else
            int m_Directory = -1;
#endif
        };

        JSONDocument::Result replace(const fs::path& path, const JSONDocument::JSON& document)
        {
            using Result = JSONDocument::Result;
            std::error_code error;
            std::string bytes;
            try
            {
                bytes = document.dump(2);
            }
            catch (const JSONDocument::JSON::exception&)
            {
                return Result::InvalidData;
            }
            auto temporary = path;
            temporary += ".tmp";
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output << bytes << '\n';
            output.close();
            if (output)
            {
#ifdef _WIN32
                if (MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                    return Result::Success;
#else
                fs::rename(temporary, path, error);
                if (!error)
                    return Result::Success;
#endif
            }
            fs::remove(temporary, error);
            return Result::Unavailable;
        }
    }

    JSONDocument::Result JSONDocument::read(const fs::path& path, JSON& value)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input)
        {
            std::error_code ec;
            return !fs::exists(path, ec) && !ec ? Result::Missing : Result::Unavailable;
        }
        auto document = JSON::parse(input, nullptr, false);
        if (input.bad())
            return Result::Unavailable;
        if (!document.is_object())
            return Result::InvalidData;
        value = std::move(document);
        return Result::Success;
    }

    JSONDocument::Result JSONDocument::readOrImport(const fs::path& path, const fs::path& previous, JSON& value)
    {
        const auto current = read(path, value);
        if (current != Result::Missing)
            return current;
        JSON imported;
        const auto legacy = read(previous, imported);
        if (legacy != Result::Success)
            return legacy;
        const auto result = initialize(path, imported);
        if (result == Result::Success)
            value = std::move(imported);
        return result;
    }

    JSONDocument::Result JSONDocument::initialize(const fs::path& path, JSON& value)
    {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        if (error || !value.is_object())
            return Result::Unavailable;
        WriteLock lock(path);
        if (!lock)
            return Result::Unavailable;
        const auto state = read(path, value);
        return state == Result::Missing ? replace(path, value) : state;
    }

    JSONDocument::Result JSONDocument::update(const fs::path& path, const std::function<bool(JSON&)>& edit, const fs::path& previous)
    {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        if (error)
            return Result::Unavailable;
        WriteLock lock(path);
        if (!lock)
            return Result::Unavailable;
        JSON document = JSON::object();
        auto state = read(path, document);
        if (state == Result::Missing && !previous.empty())
            state = read(previous, document);
        if (state != Result::Success && state != Result::Missing)
            return state;
        if (!edit(document) || !document.is_object())
            return Result::InvalidData;
        return replace(path, document);
    }
}
