#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>

namespace foundry::platform
{
    /// One JSON response. Each connection carries a single exchange.
    struct FOUNDRY_API HTTPReply
    {
        int Status;       ///< HTTP status code.
        std::string Body; ///< UTF-8 JSON.
    };

    /// Serves bounded, authenticated JSON POSTs to an IPv4 loopback endpoint on the calling worker.
    /// @param stop Runtime shutdown token.
    /// @param port Local TCP port.
    /// @param token Expected bearer token.
    /// @param handle Receives a validated route and a JSON body, borrowed for the duration of this call.
    FOUNDRY_API void ServeLocalHTTP(std::stop_token stop, std::uint16_t port, std::string_view token, const std::function<HTTPReply(std::string_view, std::string_view)>& handle);
}
