#include <foundry/interface/FrameCounter.hpp>
#include <foundry/interface/FrameStatistics.hpp>
#include <runner/tests/Suite.hpp>

#include <foundry/platform/HardwareSample.hpp>

#include <chrono>
#include <cmath>
#include <print>

/// @return Zero if rolling times, frame percentiles and independent visibility agree.
static int Run()
{
    using namespace std::chrono_literals;
    using foundry::interface::FrameCounter;
    using foundry::interface::FrameHistory;
    FrameHistory history;
    FrameHistory::Clock::time_point now = {};
    history.Record(now);
    if (history.GetTime(119) || history.GetPercentile())
        return 1;
    for (unsigned i = 1; i <= 120; ++i)
    {
        now += std::chrono::milliseconds(i);
        history.Record(now);
        if (history.GetTime(119) != static_cast<float>(i) || history.GetPercentile() != static_cast<float>((i * 95 + 99) / 100))
            return 2;
    }
    history.Record(now += 1500ms);
    if (history.GetTime(0) != 2 || history.GetTime(119) != 1500 || history.GetPercentile() != 115)
        return 3;
    for (unsigned i = 0; i < 120; ++i)
        history.Record(now += 8ms);
    if (history.GetTime(0) != 8 || history.GetPercentile() != 8)
        return 4;

    FrameCounter::SetShown(false);
    FrameCounter::SetDetailed(true);
    FrameCounter::SetScale(175);
    if (FrameCounter::IsShown() || !FrameCounter::IsDetailed() || FrameCounter::GetScale() != 175)
        return 5;
    FrameCounter::SetScale(-100);
    if (FrameCounter::GetScale() != FrameCounter::MinimumScale)
        return 6;
    FrameCounter::SetScale(500);
    if (FrameCounter::GetScale() != FrameCounter::MaximumScale)
        return 7;
    const auto hardware = foundry::platform::HardwareSample::Read();
    if (hardware.GPUBusy && (*hardware.GPUBusy < 0 || *hardware.GPUBusy > 100))
        return 8;
    if (hardware.Heat && (!std::isfinite(*hardware.Heat) || *hardware.Heat < 0))
        return 9;
    std::println("hardware: gpu={}%, clock={}/{} MHz, thermal={}, throttle={}", hardware.GPUBusy.value_or(-1), hardware.GPUMHz.value_or(-1), hardware.GPULimit.value_or(-1), hardware.Heat.value_or(-1), hardware.Throttle);
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
