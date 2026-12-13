#pragma once

#include <foundry/Export.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace foundry::platform
{
    /// Cumulative user and kernel time of one host thread.
    struct ThreadTime
    {
        std::uint32_t ID;             ///< OS thread ID.
        std::uint64_t Created;        ///< Platform birth timestamp to disambiguate reused IDs.
        std::string Name;             ///< Current OS description, if set.
        std::chrono::nanoseconds CPU; ///< Time running on a processor.
    };

    /// Process counters collected outside the title and rendering threads.
    struct ProcessUsage
    {
        std::chrono::steady_clock::time_point Time;  ///< Monotonic sample time.
        std::optional<std::chrono::nanoseconds> CPU; ///< Total process time, including exited threads.
        std::optional<std::uint64_t> Resident;       ///< Working set in bytes.
        std::vector<ThreadTime> Threads;             ///< Individually accessible threads in this process.

        /// @return All available counters for the calling process.
        FOUNDRY_API static ProcessUsage Read();
    };
}
