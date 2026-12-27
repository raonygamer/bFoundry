#include <foundry/host/Options.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <stdexcept>

namespace
{
    /// @return Zero when headless policy is explicit and independent of option order.
    int Run()
    {
        using foundry::host::Options;
        using namespace std::string_view_literals;
        const auto desktop = Options::Parse(std::array{ "--gpu-threads=2"sv });
        if (!desktop || desktop->Headless || desktop->GPUThreads != 2)
            throw std::runtime_error("Unexpected desktop policy");
        for (const auto args : { std::array{ "--headless"sv, "--gpu-threads=2"sv }, std::array{ "--gpu-threads=2"sv, "--headless"sv } })
        {
            const auto parsed = Options::Parse(args);
            if (!parsed || !parsed->Headless || parsed->GPUThreads || parsed->Uncapped || parsed->DebugHTTP || parsed->DebugWrite)
                throw std::runtime_error("Unexpected headless policy");
        }
        if (Options::Parse(std::array{ "--headless"sv, "--debug-write"sv }))
            throw std::runtime_error("Headless mode bypassed debugger policy");
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Runtime option coverage.
}
