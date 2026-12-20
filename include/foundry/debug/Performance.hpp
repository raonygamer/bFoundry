#pragma once

#include <foundry/debug/HeapUsage.hpp>
#include <foundry/platform/HardwareSample.hpp>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace foundry::debug
{
    /// One thread's share of CPU time in the most recent interval.
    struct ThreadUsage
    {
        std::uint32_t ID;             ///< Host thread ID.
        bool Runner;                  ///< Registered by this host thread, independent of inherited OS names.
        bool Pinned;                  ///< Main frame path, fixed above the scrolling rows.
        std::string Name;             ///< May be empty.
        std::optional<float> Percent; ///< Empty until the thread has two readings.
    };

    /// One point on the process history. Missing counters produce gaps.
    struct PerformancePoint
    {
        std::chrono::steady_clock::time_point Time; ///< Monotonic time of collection.
        std::optional<float> CPU;                   ///< Percent of a single core across all threads.
        std::optional<std::uint64_t> Resident;      ///< Resident bytes of bRunner and all loaded libraries.
        std::optional<HeapUsage> Heap;              ///< Title C runtime heap only.
    };

    /// Immutable sample retained by consumers independently of the collector.
    struct PerformanceSample
    {
        std::vector<PerformancePoint> History; ///< Up to thirty seconds, newest last.
        std::vector<ThreadUsage> Threads;      ///< Named roles first, followed by workers in load order.
        platform::HardwareSample Hardware;     ///< Latest slow sensor readings.
    };

    /// Samples on demand on an independent host thread, even while the guest is parked.
    class FOUNDRY_API Performance
    {
    public:
        /// @param cpu Machine whose address space contains the title heap.
        explicit Performance(const bjit::guest::Machine& cpu);
        /// Stops the sampler before the runtime releases its title symbols.
        ~Performance();

        /// Requests a sample if the last one is older than a quarter second.
        /// @return Most recent complete sample, null until the first one arrives.
        std::shared_ptr<const PerformanceSample> GetLatest();

    private:
        /// @param stop Runtime shutdown request.
        void Collect(std::stop_token stop);

        const bjit::guest::Machine& machine;             ///< Owned by the runner.
        std::mutex mutex;                                ///< Protects publication and demand only.
        std::condition_variable_any ready;               ///< Woken by new demand or shutdown.
        bool requested = false;                          ///< Coalesces requests during collection.
        std::shared_ptr<const PerformanceSample> latest; ///< Shared with all consumers.
        std::jthread worker;                             ///< Created on first use and joined before the mutex is destroyed.
    };
}
