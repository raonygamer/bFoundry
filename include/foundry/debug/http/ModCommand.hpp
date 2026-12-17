#pragma once

#include <foundry/debug/http/Command.hpp>

#include <functional>
#include <string>
#include <string_view>

namespace foundry::debug::http
{
    /// A debugger command answered by a mod, at the mod's ID, a dot and the command's name, as in `/v1/my-mod.capture`.
    ///
    /// Owned by the mod from Start through Stop.
    ///
    /// @note Construct and destroy on the title thread, where the handler also runs.
    class FOUNDRY_API ModCommand
    {
    public:
        /// Answers a request with an object or array. An `error` member reports a refusal as HTTP 409.
        ///
        /// @note Keep it short, since the frame waits for it. For longer work return `{"pending": true}` and answer
        ///       a later request. Exceptions from missing or mistyped arguments become HTTP 400.
        using Handler = std::function<JSON(const Command&)>;

        /// What a command may do, which decides whether it needs a write grant.
        enum class Effect : std::uint8_t
        {
            Read,  ///< Leaves the game and the mod as they are.
            Change ///< Alters either, so the server requires `--debug-write`.
        };

        /// Registers the command, throwing std::invalid_argument for a bad or taken name or an empty handler.
        ///
        /// @param mod ID of the owning mod, from its ModContext.
        /// @param name Lowercase letters, digits and hyphens, starting with a letter.
        /// @param effect Whether requests change anything.
        /// @param summary Arguments and result in a sentence, shown by `commands`.
        /// @param handler Reply for each request.
        ModCommand(std::string_view mod, std::string_view name, Effect effect, std::string summary, Handler handler);
        /// Withdraws the command.
        ~ModCommand();
        ModCommand(const ModCommand&) = delete;
        ModCommand& operator=(const ModCommand&) = delete;

        /// @param route Name after `/v1/`.
        /// @return Whether it has the form of a mod's command, registered or not.
        static bool IsRoute(std::string_view route) noexcept;
        /// @param route Name after `/v1/`.
        /// @return Whether it is registered as a read.
        static bool OnlyReads(std::string_view route);
        /// Calls the handler.
        ///
        /// @param command Request whose name is a route.
        /// @return The mod's reply, or an error for an unknown route.
        static JSON Run(const Command& command);
        /// @return Registered routes with their summaries, in start order.
        static JSON Describe();

    private:
        std::string route;   ///< Mod ID and name joined by a dot.
        std::string summary; ///< Copied help text.
        Effect effect;       ///< Permission needed.
        Handler handler;     ///< Mod code, called without holding the registry.
    };
}
