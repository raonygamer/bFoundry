#include <foundry/host/Options.hpp>
#include <foundry/ui/debug/DebugMenuAccess.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <stdexcept>

namespace
{
    /// @return Zero when headless policy is explicit and independent of option order.
    int Run()
    {
        using foundry::host::LaunchOptions;
        using foundry::host::Options;
        using namespace std::string_view_literals;
        const auto desktop = LaunchOptions::Parse({});
        if (!desktop || desktop->Headless || desktop->Cheats || desktop->GPUThreads != 1)
            throw std::runtime_error("Unexpected desktop policy");
        const auto synchronous = LaunchOptions::Parse(std::array{ "--gpu-threads=0"sv });
        if (!synchronous || synchronous->GPUThreads || synchronous->Headless || synchronous->Cheats)
            throw std::runtime_error("Synchronous playback changed independent launch policies");
        if (LaunchOptions::Parse(std::array{ "--native-renderer=off"sv }))
            throw std::runtime_error("Removed renderer selection still accepted");
        const auto interactive = LaunchOptions::Parse(std::array{ "--cheats"sv });
        if (!interactive || !interactive->Cheats || interactive->DebugHTTP || interactive->DebugWrite)
            throw std::runtime_error("F7 permission should enable only the local menu");
        const auto http = LaunchOptions::Parse(std::array{ "--debug-http=43301"sv, "--debug-write"sv });
        if (!http || !http->DebugWrite || http->Cheats)
            throw std::runtime_error("Debugger write access unexpectedly enabled F7");
        foundry::ui::debug::DebugMenuAccess request;
        if (request.IsDenied())
            throw std::runtime_error("Ordinary play denied F7");
        request.Deny();
        request.Deny();
        if (!request.IsDenied())
            throw std::runtime_error("Multiple restrictions re-enabled F7");
        for (const auto args : { std::array{ "--headless"sv, "--gpu-threads=2"sv }, std::array{ "--gpu-threads=2"sv, "--headless"sv } })
        {
            const auto parsed = LaunchOptions::Parse(args);
            if (!parsed || !parsed->Headless || parsed->GPUThreads || parsed->Uncapped || parsed->DebugHTTP || parsed->DebugWrite)
                throw std::runtime_error("Unexpected headless policy");
        }
        const auto host = Options::Parse(std::array{ "--gpu-threads=1"sv });
        if (!host || host->GPUThreads != 1)
            throw std::runtime_error("Unexpected host flags");
        if (LaunchOptions::Parse(std::array{ "--headless"sv, "--debug-write"sv }))
            throw std::runtime_error("Headless mode bypassed debugger policy");
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Runtime option coverage.
}
