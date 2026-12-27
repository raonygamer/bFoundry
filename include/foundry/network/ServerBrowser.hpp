#pragma once

#include <foundry/network/Packet.hpp>
#include <foundry/network/Transport.hpp>

#include <memory>

namespace foundry::network
{
    /// Connectionless IPv4 discovery. No context, server or player is created by a query.
    /// @note Use on the title thread. Replies are untrusted and never enter the connected packet listener.
    class FOUNDRY_API ServerBrowser final
    {
    public:
        /// @param context Qualified ID of the advertised network context.
        explicit ServerBrowser(Identifier context);
        /// Closes the query socket and discards pending replies.
        ~ServerBrowser();
        /// @param destination Numeric IPv4 address or limited broadcast and server UDP port.
        /// @return Success if a probe was sent. Repeat while browsing to refresh results.
        Result Query(const Endpoint& destination);
        /// @param address Source of the next valid reply.
        /// @param packet Decoder for the expected advertisement type.
        /// @return True on one matching reply. Bounds the number of rejected frames per call.
        bool Receive(Endpoint& address, Packet& packet);

    private:
        class Socket;                   ///< Lazily opened platform receiver.
        std::unique_ptr<Socket> socket; ///< Private to this search.
    };
}
