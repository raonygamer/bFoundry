#pragma once

#include <cstdint>
#include <cstdio>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace foundry
{
    /// Severity controlling the label written before a log message.
    enum class LogLevel : std::uint8_t
    {
        Info,    ///< Expected activity without an extra severity label.
        Warning, ///< A feature was skipped or restored to a default and the game can continue.
        Error    ///< An operation failed.
    };

    namespace detail
    {
        /// Callback bound separately by each module, null to use standard error.
        inline void (*LogSink)(std::string_view line) = nullptr;
        inline std::string LogSource = "foundry"; ///< Runtime name or mod ID prefixed to lines from this library.

        /// Binds this library to bRunner's log on startup, through Mod::Initialize for a mod.
        ///
        /// @param source Module name or ID to copy.
        /// @param sink Receiver for a line valid only during the callback, or null for standard error.
        inline void InitializeLog(std::string_view source, void (*sink)(std::string_view line))
        {
            LogSource = source;
            LogSink = sink;
        }
    }

    /// Writes thread-safe log lines under the runtime name or the calling mod's ID.
    ///
    /// Before Mod::Initialize the library writes to standard error. Lines take the form `my-mod: text`, `my-mod:
    /// warning: text` or `my-mod: error: text`.
    class Logger
    {
    public:
        /// Formats a trace of routine activity, such as a page shown or an atlas built. Only debug builds of the
        /// calling module write it; release builds still evaluate the arguments.
        ///
        /// @tparam Arguments Types used to check the format string.
        /// @param format Message format without the module name or severity label.
        /// @param arguments Values to format into the message.
        template <typename... Arguments>
        static void Debug([[maybe_unused]] std::format_string<Arguments...> format, [[maybe_unused]] Arguments&&... arguments)
        {
#ifndef NDEBUG
            Write(LogLevel::Info, std::format(format, std::forward<Arguments>(arguments)...));
#endif
        }

        /// Formats an informational message about normal operation.
        ///
        /// @tparam Arguments Types used to check the format string.
        /// @param format Message format without the module name or severity label.
        /// @param arguments Values to format into the message.
        template <typename... Arguments>
        static void Info(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Info, std::format(format, std::forward<Arguments>(arguments)...));
        }

        /// Reports a recoverable problem or a fallback to defaults.
        ///
        /// @tparam Arguments Types used to check the format string.
        /// @param format Message format without the module name or severity label.
        /// @param arguments Values to format into the message.
        template <typename... Arguments>
        static void Warn(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Warning, std::format(format, std::forward<Arguments>(arguments)...));
        }

        /// Reports an operation that failed.
        ///
        /// @tparam Arguments Types used to check the format string.
        /// @param format Message format without the module name or severity label.
        /// @param arguments Values to format into the message.
        template <typename... Arguments>
        static void Error(std::format_string<Arguments...> format, Arguments&&... arguments)
        {
            Write(LogLevel::Error, std::format(format, std::forward<Arguments>(arguments)...));
        }

        /// Sends a complete line with the current module name and severity label.
        ///
        /// @param level Severity of the message.
        /// @param message Message body copied into the line.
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
