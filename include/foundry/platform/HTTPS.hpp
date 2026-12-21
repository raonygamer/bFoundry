#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <ostream>
#include <stop_token>
#include <string>
#include <utility>

/// Synchronous host networking for background jobs.
namespace foundry::platform
{
    /// Validated HTTPS destination and bounded body receiver for one GET request.
    ///
    /// @note Use on a worker. The application validates each redirect before the next request.
    struct FOUNDRY_API HTTPSRequest
    {
        std::string Host;        ///< DNS name without credentials or port.
        std::string Path;        ///< Absolute escaped path including any query.
        std::ostream& Output;    ///< Receives only a successful response.
        std::uint64_t Remaining; ///< Hard byte budget decremented for every chunk.
        std::stop_token Stop;    ///< Cooperative cancellation during reads.

        std::pair<std::string, std::string> Header = {}; ///< Optional header supplied by the caller for this request alone.

        /// Streams one chunk without propagating exceptions through host callbacks.
        ///
        /// @param bytes Borrowed response bytes.
        /// @param size Length of the chunk.
        /// @return False on cancellation, excess data or a failed write.
        bool Write(const char* bytes, std::size_t size) noexcept;

        /// Performs one certificate-verified request without automatic redirects.
        ///
        /// @return Empty on HTTP 200, otherwise the next location for a redirect. Throws on failure.
        std::string Get();
    };
}
