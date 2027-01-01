#include <foundry/host/Options.hpp>

#include <runner/Option.hpp>

#include <charconv>
#include <thread>

namespace foundry::host
{
    namespace
    {
        using Entry = runner::Option<LaunchOptions>; ///< One command-line option for BLACK.

        /// @return Options shared by parsing and help.
        std::span<const Entry> GetOptions()
        {
            static const Entry Entries[] = {
                { "native-renderer", "", "Use the experimental native renderer. Incomplete scene and menu coverage.", Entry::SwitchOf(&LaunchOptions::NativeRenderer) },
                { "headless", "", "Run without a window, graphics device, controllers or audio device.", Entry::SwitchOf(&Options::Headless) },
                { "console-timing", "", "Keeps the console's 30 frames a second, for comparing.", Entry::SwitchOf(&Options::ConsoleTiming) },
                { "uncapped", "", "Lets frames go without waiting for the display, for measuring; the game runs fast.", Entry::SwitchOf(&Options::Uncapped) },
                { "debug-http", "<port>", "Serve local debug requests on 127.0.0.1. Requires BRUNNER_DEBUG_TOKEN (32 or more characters).", [](LaunchOptions& line, std::string_view value) -> std::optional<std::string>
            {
                std::uint16_t port = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), port);
                if (error != std::errc{} || end != value.data() + value.size() || port == 0)
                {
                    return "needs a port from 1 to 65535";
                }
                line.DebugHTTP = port;
                return std::nullopt;
            } },
                { "cheats", "", "Enable the in-game F7 debug menu where permitted.", Entry::SwitchOf(&LaunchOptions::Cheats) },
                { "debug-write", "", "Permit authenticated debug clients to change game state or control execution.", Entry::SwitchOf(&Options::DebugWrite) },
                { "write-tracking", "", "Tracks the game's writes to its memory, so that textures and vertices are checked only when written. On by default.", Entry::SwitchOf(&Options::WriteTracking) },
                { "translation-rules", "", "Lets the runtime translate the game's instructions its own way where that is faster. On by default; off for comparing.", Entry::SwitchOf(&Options::TranslationRules) },
                { "gpu-threads", "<0, 1 or 2>", "Threads for the NV2A layer and the renderer apart from the game's: one each, one for both, or none. Default: 2 on processors that run six threads or more at once, else 1.", [](LaunchOptions& line, std::string_view value) -> std::optional<std::string>
            {
                std::uint32_t threads = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), threads);
                if (error != std::errc{} || end != value.data() + value.size() || threads > 2)
                {
                    return std::format("is 0, 1 or 2, not {}", value);
                }
                line.GPUThreads = threads;
                return std::nullopt;
            } },
            };
            return Entries;
        }
    }

    std::expected<Options, std::string> Options::Parse(std::span<const std::string_view> arguments)
    {
        auto parsed = LaunchOptions::Parse(arguments);
        if (!parsed)
            return std::unexpected(parsed.error());
        return static_cast<const Options&>(*parsed);
    }

    std::expected<LaunchOptions, std::string> LaunchOptions::Parse(std::span<const std::string_view> arguments)
    {
        LaunchOptions options;
        options.GPUThreads = std::thread::hardware_concurrency() >= 6 ? 2 : 1;
        for (std::string_view argument : arguments)
        {
            const auto applied = Entry::Apply(GetOptions(), argument, options);
            if (!applied)
                return std::unexpected(applied.error());
            if (!*applied)
                return std::unexpected(std::format("unknown option {}", argument.substr(0, argument.find('='))));
        }
        if (options.DebugWrite && !options.DebugHTTP)
            return std::unexpected("--debug-write requires --debug-http=<port>");
        if (options.Headless)
            options.GPUThreads = 0;
        return options;
    }

    std::string Options::GetUsage()
    {
        return Entry::Usage(GetOptions());
    }
}
