#pragma once

#include <foundry/Export.hpp>

#include <chrono>
#include <cstdint>
#include <span>
#include <stop_token>
#include <string_view>

/// Native host services used by the runtime.
namespace foundry::platform
{
    /// Owns one nonblocking IPv4 socket restricted to loopback.
    class FOUNDRY_API LocalSocket
    {
    public:
        /// Starts without an endpoint.
        LocalSocket() = default;
        /// Closes the endpoint and releases any platform startup reference.
        ~LocalSocket();
        LocalSocket(const LocalSocket&) = delete;
        LocalSocket& operator=(const LocalSocket&) = delete;

        /// Opens a local listener.
        /// @param port TCP port.
        /// @return False if unavailable or already initialized.
        bool Listen(std::uint16_t port);
        /// Takes one connection from a ready listener.
        /// @param listener Active listener which outlives the connection.
        /// @return False when accepting or configuring the socket fails.
        bool Accept(const LocalSocket& listener);
        /// Polls readiness in bounded intervals.
        /// @param writing True when waiting for send space instead of data.
        /// @param stop Listener shutdown.
        /// @param until Absolute deadline.
        /// @return False after cancellation, deadline or connection loss.
        bool Wait(bool writing, std::stop_token stop, std::chrono::steady_clock::time_point until) const;
        /// Reads available request data.
        /// @param bytes Free space in the request buffer.
        /// @return Number read, zero on disconnect or error.
        std::size_t Receive(std::span<char> bytes) const;
        /// Sends part of a response without waiting.
        /// @param bytes Remaining response data.
        /// @return Number sent, zero on disconnect or error.
        std::size_t Send(std::string_view bytes) const;

    private:
#if defined(_WIN32)
        std::uintptr_t handle = UINTPTR_MAX; ///< Native socket.
        bool started = false;                ///< Listener owns a Winsock reference.
#else
        int handle = -1; ///< File descriptor.
#endif
    };
}
