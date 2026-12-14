#pragma once

#include <foundry/Export.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>

namespace foundry
{
    class Runtime;
}

/// Authenticated debugger commands shared with local development tools.
namespace foundry::debug::http
{
    /// JSON value exchanged by request dispatchers.
    using JSON = nlohmann::json;

    /// One operation and its validated JSON arguments. Only the owning thread executes the operation.
    struct FOUNDRY_API Command
    {
        Runtime& Owner;   ///< Services valid through worker shutdown.
        std::string Name; ///< Versioned route without the prefix.
        JSON Arguments;   ///< Object containing only parameters, no executable expressions.

        /// @param key Required nonnegative integer field.
        /// @return A validated value in the guest word range.
        std::uint32_t Number(const char* key) const;
        /// @return Whether the operation is permitted without a write grant.
        bool ReadOnly() const;
        /// @return Whether this operation needs a title-thread turn.
        bool OnTitle() const;
        /// @return Host inspection or execution result.
        JSON Host() const;
        /// @return Mission or feature response at a frame boundary.
        JSON Title() const;

    private:
        /// @return Settings catalog or the outcome of one page interaction.
        JSON Options() const;
        /// @return Function search results, linked disassembly or a cache operation result.
        JSON Functions() const;
    };
}
