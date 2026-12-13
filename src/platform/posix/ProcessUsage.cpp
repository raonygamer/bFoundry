#include <foundry/platform/ProcessUsage.hpp>

#include <charconv>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <memory>
#include <string_view>
#include <unistd.h>

namespace foundry::platform
{
    namespace
    {
        /// @param entry Directory name under the current process's task list.
        /// @param frequency Kernel accounting ticks per second.
        /// @param usage Receives a sample only for a complete, readable thread record.
        void ReadThread(std::string_view entry, long frequency, ProcessUsage& usage)
        {
            std::uint32_t id = 0;
            const auto parsed = std::from_chars(entry.data(), entry.data() + entry.size(), id);
            if (parsed.ec != std::errc{} || parsed.ptr != entry.end())
            {
                return;
            }

            // The comm field may contain spaces, parentheses and even newlines.
            std::ifstream input("/proc/self/task/" + std::string(entry) + "/stat");
            std::string line;
            if (!std::getline(input, line, '\0'))
                return;
            const auto open = line.find('(');
            const auto close = line.rfind(')');
            if (open == std::string::npos || close == std::string::npos || close <= open || close + 2 >= line.size())
                return;
            std::string_view remaining(line);
            remaining.remove_prefix(close + 2);
            std::uint64_t ticks = 0;
            std::uint64_t started = 0;
            for (int field = 3; field <= 22; ++field)
            {
                const auto space = remaining.find(' ');
                if (space == std::string::npos)
                    return;
                if (field == 14 || field == 15 || field == 22)
                {
                    std::uint64_t value = 0;
                    const auto token = std::from_chars(remaining.data(), remaining.data() + space, value);
                    if (token.ec != std::errc{} || token.ptr != remaining.data() + space)
                        return;
                    if (field == 22)
                        started = value;
                    else
                        ticks += value;
                }
                remaining.remove_prefix(space + 1);
            }
            using namespace std::chrono;
            const auto cpu = duration_cast<nanoseconds>(duration<double>(static_cast<double>(ticks) / static_cast<double>(frequency)));
            usage.Threads.push_back({ id, started, line.substr(open + 1, close - open - 1), cpu });
        }
    }

    ProcessUsage ProcessUsage::Read()
    {
        ProcessUsage result;
        result.Time = std::chrono::steady_clock::now();
        timespec time = {};
        if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time) == 0)
        {
            result.CPU = std::chrono::seconds(time.tv_sec) + std::chrono::nanoseconds(time.tv_nsec);
        }
        const long size = sysconf(_SC_PAGESIZE);
        std::uint64_t mapped = 0;
        std::uint64_t resident = 0;
        if (size > 0 && std::ifstream("/proc/self/statm") >> mapped >> resident)
        {
            result.Resident = resident * static_cast<std::uint64_t>(size);
        }
        const long frequency = sysconf(_SC_CLK_TCK);
        std::unique_ptr<DIR, int (*)(DIR*)> folder(opendir("/proc/self/task"), closedir);
        if (folder && frequency > 0)
        {
            while (const auto* item = readdir(folder.get()))
            {
                ReadThread(item->d_name, frequency, result);
            }
        }
        return result;
    }
}
