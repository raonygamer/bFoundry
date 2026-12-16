#pragma once

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <string>

namespace foundry::mods
{
    /// Time left in a single generation run, sampled by the worker at publication boundaries.
    /// The owner chooses cost units and excludes cache hits from measured work.
    class GenerationTime
    {
    public:
        using Clock = std::chrono::steady_clock; ///< Monotonic elapsed time, including deliberate throttling.

        /// @param work Newly generated units since the last sample, zero for a cache hit.
        /// @param now Completion time of this batch.
        void Record(double work, Clock::time_point now = Clock::now())
        {
            // The first result includes model loading. An idle scan of cached
            // files also breaks the timing interval for the next fresh result.
            if (work > 0 && measuring && now > last)
            {
                const double delta = std::chrono::duration<double>(now - last).count();
                const double keep = std::exp(-delta / 60.);
                seconds = seconds * keep + delta;
                units = units * keep + work;
            }
            measuring = work > 0;
            last = now;
        }

        /// @param remaining Pending units in the same scale, excluding known cache hits.
        /// @return Compact estimate once there is enough data to measure throughput.
        std::string Estimate(double remaining) const
        {
            if (remaining <= 0)
                return "0S";
            if (seconds < 2 || units <= 0)
                return "ESTIMATING";
            const auto left = static_cast<std::uint64_t>(std::ceil(remaining * seconds / units));
            if (left >= 3600)
            {
                const auto minutes = (left + 59) / 60;
                return std::format("{}H {:02}M", minutes / 60, minutes % 60);
            }
            if (left >= 60)
                return std::format("{}M {:02}S", left / 60, left % 60);
            return std::format("{}S", left);
        }

    private:
        Clock::time_point last = {}; ///< Last observation in this run.
        double seconds = 0;          ///< Elapsed time weighted toward recent batches.
        double units = 0;            ///< Generated work over the same intervals.
        bool measuring = false;      ///< Whether the previous observation contained new work.
    };
}
