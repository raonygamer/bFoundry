#pragma once

#include <cstdint>
#include <cstdio>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace foundry
{
    enum class LogLevel : std::uint8_t
    {
        Info,
        Warning,
        Error
    };

    namespace detail
    {
        // This library's log: bRunner's, and the name its lines go under. Each module has
        // its own, which it binds as it starts.
        inline void (*LogSink)(std::string_view line) = nullptr;
        inline std::string LogSource = "foundry";

        // Binds this library's log to sink, its lines under source: a mod's through
        // Mod::initialize, the runtime's for itself.
        inline void InitializeLog(std::string_view source, void (*sink)(std::string_view line))
        {
            LogSource = source;
            LogSink = sink;
        }
    }

    // Writes lines to bRunner's log, each under the name of the module that writes it, the
    // runtime's or a mod's ID: "my-mod: text", "my-mod: warning: text" and
    // "my-mod: error: text". Before Mod::initialize, to standard error. Thread-safe.
    //
    // Info tells of what happens as expected; a warning, of something left out or put back
    // to its default, which the game runs on without; an error, of something that failed.
    class Logger
    {
    public:
        template <typename... Arguments>
        static void Info(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Info, std::format(format, std::forward<Arguments>(arguments)...));
        }

        template <typename... Arguments>
        static void Warn(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Warning, std::format(format, std::forward<Arguments>(arguments)...));
        }

        template <typename... Arguments>
        static void Error(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Error, std::format(format, std::forward<Arguments>(arguments)...));
        }

        static void Write(LogLevel level, std::string_view message)
        {
            constexpr std::string_view Labels[] = { "", "warning: ", "error: " };
            const std::string line = std::format("{}: {}{}", detail::LogSource, Labels[static_cast<std::size_t>(level)], message);
            if (detail::LogSink)
            {
                detail::LogSink(line);
            }
            else
            {
                std::fprintf(stderr, "%s\n", line.c_str());
            }
        }
    };
}
