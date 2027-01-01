#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace foundry::host
{
    /// Command-line policy for BLACK and its host services.
    struct FOUNDRY_API Options
    {
        bool ConsoleTiming = false;   ///< Retain the console's fixed simulation step.
        bool Uncapped = false;        ///< Disable presentation waits for benchmarking.
        bool WriteTracking = true;    ///< Observe guest writes to graphics resources.
        bool TranslationRules = true; ///< Install title-specific translation rules.
        bool DebugWrite = false;      ///< Allow authenticated debug clients to change state.
        bool Headless = false;        ///< Run without display, GPU, physical controllers or audio devices.
        std::uint16_t DebugHTTP = 0;  ///< Local debug server port, zero to disable.
        std::uint32_t GPUThreads = 2; ///< Dedicated graphics threads, from zero to two.

        /// @param arguments Options delegated to this runtime by bRunner.
        /// @return Validated options or a command-line error.
        static std::expected<Options, std::string> Parse(std::span<const std::string_view> arguments);

        /// @return Help for the runtime's private flags.
        static std::string GetUsage();
    };

    /// Launch choices that need not live in the shared host context.
    struct FOUNDRY_API LaunchOptions : Options
    {
        bool NativeRenderer = false; ///< Use the experimental native scene instead of GPU method decoding.
        bool Cheats = false;         ///< Allow the F7 workspace when no mod restricts it.

        /// @param arguments Runtime flags passed by bRunner.
        /// @return Host and launch options, or the first invalid argument.
        static std::expected<LaunchOptions, std::string> Parse(std::span<const std::string_view> arguments);
    };
}
