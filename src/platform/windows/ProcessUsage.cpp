#include <foundry/platform/ProcessUsage.hpp>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <psapi.h>
#include <tlhelp32.h>

#include <memory>

namespace foundry::platform
{
    namespace
    {
        /// @param time Windows timestamp.
        /// @return 100 ns ticks without alignment assumptions.
        std::uint64_t Ticks(FILETIME time)
        {
            return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
        }

        /// @param thread Open thread with query rights.
        /// @return Host thread description as UTF-8, empty for an unnamed thread.
        std::string GetName(HANDLE thread)
        {
            PWSTR value = nullptr;
            if (FAILED(GetThreadDescription(thread, &value)) || !value)
                return {};
            std::unique_ptr<WCHAR, decltype(&LocalFree)> description(value, LocalFree);
            const int bytes = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
            if (bytes <= 1)
                return {};
            std::string name(bytes, '\0');
            if (!WideCharToMultiByte(CP_UTF8, 0, value, -1, name.data(), bytes, nullptr, nullptr))
                return {};
            name.pop_back();
            return name;
        }
    }

    ProcessUsage ProcessUsage::Read()
    {
        ProcessUsage result;
        result.Time = std::chrono::steady_clock::now();
        FILETIME start, end, kernel, user;
        const auto process = GetCurrentProcess();
        if (GetProcessTimes(process, &start, &end, &kernel, &user))
        {
            result.CPU = std::chrono::nanoseconds(100 * (Ticks(kernel) + Ticks(user)));
        }
        PROCESS_MEMORY_COUNTERS counters = {};
        if (K32GetProcessMemoryInfo(process, &counters, sizeof(counters)))
            result.Resident = counters.WorkingSetSize;
        const auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return result;
        std::unique_ptr<void, decltype(&CloseHandle)> owner(snapshot, CloseHandle);
        THREADENTRY32 entry = {};
        entry.dwSize = sizeof(entry);
        if (!Thread32First(snapshot, &entry))
            return result;
        do
        {
            if (entry.th32OwnerProcessID != GetCurrentProcessId())
                continue;
            std::unique_ptr<void, decltype(&CloseHandle)> thread(OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID), CloseHandle);
            if (thread && GetProcessIdOfThread(thread.get()) == GetCurrentProcessId() && GetThreadTimes(thread.get(), &start, &end, &kernel, &user))
            {
                result.Threads.push_back({ entry.th32ThreadID, Ticks(start), GetName(thread.get()), std::chrono::nanoseconds(100 * (Ticks(kernel) + Ticks(user))) });
            }
        }
        while (Thread32Next(snapshot, &entry));
        return result;
    }
}
