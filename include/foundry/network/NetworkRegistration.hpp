#pragma once

#include <foundry/network/NetworkContext.hpp>

namespace foundry::network
{
    /// Move-only owner of a registered context. Releasing this token stops
    /// the endpoint and removes the context, even if readers kept their views.
    class FOUNDRY_API NetworkRegistration
    {
    public:
        /// Creates an empty token.
        NetworkRegistration() = default;
        /// @param other Registration to take.
        NetworkRegistration(NetworkRegistration&& other) noexcept;
        /// @param other Registration replacing the current one.
        /// @return This token.
        NetworkRegistration& operator=(NetworkRegistration&& other) noexcept;
        /// Unregisters the context.
        ~NetworkRegistration();

        /// @return Whether this registration is still live.
        explicit operator bool() const noexcept
        {
            return static_cast<bool>(context);
        }

        /// @return View shared with observers.
        NetworkContext GetContext() const noexcept
        {
            return context;
        }

        /// Starts a local server without blocking for clients.
        /// @param address Local numeric address. Defaults to an ephemeral loopback port.
        /// @param transports Protocols to open. None selects only the default.
        /// @param dedicated Omit the host's in-process client.
        /// @return Success after binding all requested protocols, or a failure with none bound.
        Result Listen(const Endpoint& address = {}, Transport transports = Transport::None, bool dedicated = false);
        /// Begins an asynchronous connection. Subscribe before calling to observe its result.
        /// @param address Numeric server address with a nonzero port.
        /// @param transports Protocols required. None selects only the default.
        /// @return Whether the attempt started. Completion reaches the connection listener.
        Result Connect(const Endpoint& address, Transport transports = Transport::None);
        /// Opts a listening UDP server into connectionless discovery on the same port.
        /// @param packet Listing to serialize once, or null to stop answering queries.
        /// @return Success or an error for a closed endpoint, missing UDP or invalid listing.
        Result Advertise(const Packet* packet);
        /// @param peer Guest of this local server.
        /// @return False for a stale, local or foreign connection.
        bool Disconnect(const Connection& peer);
        /// @param properties New snapshot. Publishes an update only on a change.
        /// @return Success or a closed context or invalid key error.
        Result Update(NetworkProperties properties);
        /// Closes the active endpoint, retaining subscriptions and registration.
        void Close() noexcept;
        /// Removes the registration. Safe inside a network callback.
        void Reset() noexcept;

    private:
        friend class NetworkContextRegistry;
        /// @param view Handle to the new registration.
        explicit NetworkRegistration(NetworkContext view) noexcept;
        /// @param address Local or remote endpoint.
        /// @param transports Explicit requested protocols or None.
        /// @param listen Whether to bind a server.
        /// @param dedicated Whether to omit the local host player.
        /// @return Success after opening or starting the connection attempt.
        Result Open(const Endpoint& address, Transport transports, bool listen, bool dedicated);

        NetworkContext context; ///< Sole owner token for this registration.
    };
}
