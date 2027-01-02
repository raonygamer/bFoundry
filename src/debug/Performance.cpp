#include <foundry/debug/Performance.hpp>
#include <foundry/platform/ProcessUsage.hpp>
#include <runner/platform/ThreadName.hpp>

#include <algorithm>
#include <array>
#include <unordered_map>

namespace foundry::debug
{
    namespace
    {
        using namespace std::chrono_literals;

        /// Shortest interval between OS queries.
        constexpr auto Interval = 250ms;

        /// Roles pinned above the scrolling thread list, in display order.
        constexpr std::array<std::string_view, 3> Pinned = { "Title Thread", "Main Thread", "Render Thread" };

        /// @param thread Current process reading.
        /// @return Stable ordering for the frame path, named support roles and other workers.
        unsigned Rank(const ThreadUsage& thread)
        {
            if (!thread.Runner)
            {
                return Pinned.size() + 1;
            }
            return static_cast<unsigned>(std::ranges::find(Pinned, thread.Name) - Pinned.begin());
        }

        /// @param current Latest cumulative OS readings.
        /// @param previous Prior readings from the same host process.
        /// @param sample Current sample including the latest history point.
        void Calculate(const platform::ProcessUsage& current, const platform::ProcessUsage& previous, PerformanceSample& sample)
        {
            using namespace std::chrono;
            const double elapsed = duration<double>(current.Time - previous.Time).count();
            const bool continuous = elapsed > 0 && elapsed <= 1.;
            auto percent = [elapsed, continuous](nanoseconds after, nanoseconds before) -> std::optional<float>
            {
                if (!continuous || after < before)
                    return std::nullopt;
                return static_cast<float>(100. * duration<double>(after - before).count() / elapsed);
            };
            if (current.CPU && previous.CPU)
            {
                sample.History.back().CPU = percent(*current.CPU, *previous.CPU);
            }

            std::unordered_map<std::uint32_t, const platform::ThreadTime*> prior;
            for (const auto& thread : previous.Threads) prior.emplace(thread.ID, &thread);
            const auto roles = runner::platform::GetThreadLabels();
            sample.Threads.reserve(current.Threads.size());
            for (const auto& thread : current.Threads)
            {
                std::optional<float> share;
                const auto found = prior.find(thread.ID);
                if (found != prior.end() && found->second->Created == thread.Created)
                {
                    share = percent(thread.CPU, found->second->CPU);
                }
                const auto role = roles.find(thread.ID);
                const bool named = role != roles.end();
                sample.Threads.push_back({ thread.ID, named, false, named ? role->second : thread.Name, share });
                sample.Threads.back().Pinned = Rank(sample.Threads.back()) < Pinned.size();
            }
            std::ranges::sort(sample.Threads, [](const ThreadUsage& left, const ThreadUsage& right)
            {
                if (Rank(left) != Rank(right))
                {
                    return Rank(left) < Rank(right);
                }
                if (left.Runner && left.Name != right.Name)
                {
                    return left.Name < right.Name;
                }
                if (left.Percent != right.Percent)
                    return left.Percent > right.Percent;
                return left.ID < right.ID;
            });
        }
    }

    Performance::Performance(const bjit::guest::Machine& cpu) :
        machine(cpu)
    {
    }

    Performance::~Performance() = default;

    std::shared_ptr<const PerformanceSample> Performance::GetLatest()
    {
        std::lock_guard lock(mutex);
        if (!worker.joinable())
        {
            worker = std::jthread([this](std::stop_token stop)
            {
                Collect(stop);
            });
        }
        if (!requested && (!latest || std::chrono::steady_clock::now() - latest->History.back().Time >= Interval))
        {
            requested = true;
            ready.notify_one();
        }
        return latest;
    }

    void Performance::Collect(std::stop_token stop)
    {
        runner::platform::NameThisThread("Debug counters");
        platform::ProcessUsage previous;
        platform::HardwareSample hardware;
        std::chrono::steady_clock::time_point nextReading = {};
        std::vector<PerformancePoint> history;
        while (!stop.stop_requested())
        {
            {
                std::unique_lock lock(mutex);
                if (!ready.wait(lock, stop, [this]
                {
                    return requested;
                }))
                    return;
            }
            auto current = platform::ProcessUsage::Read();
            auto sample = std::make_shared<PerformanceSample>();
            std::erase_if(history, [&current](const auto& point)
            {
                return current.Time - point.Time >= 30s;
            });
            history.push_back({ current.Time, std::nullopt, current.Resident, HeapUsage::Read(machine) });
            if (current.Time >= nextReading)
            {
                hardware = platform::HardwareSample::Read();
                nextReading = std::chrono::steady_clock::now() + 1s;
            }
            sample->Hardware = hardware;
            sample->History = history;
            Calculate(current, previous, *sample);
            history.back() = sample->History.back();
            previous = std::move(current);
            std::lock_guard lock(mutex);
            latest = std::move(sample);
            requested = false;
        }
    }
}
