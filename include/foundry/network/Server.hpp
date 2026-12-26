#pragma once

#include <foundry/network/Client.hpp>

namespace foundry::network
{
    /// Endpoint hosting the current context.
    class FOUNDRY_API Server
    {
    public:
        /// Releases the endpoint view, without stopping the owner.
        virtual ~Server() = default;
        /// @return Whether this machine runs the server.
        virtual bool IsLocal() const noexcept = 0;

        /// @return Address at startup, with the assigned port when an ephemeral port was requested.
        const Endpoint& GetEndpoint() const noexcept
        {
            return address;
        }

    protected:
        /// @param endpoint Local bind address or remote server address.
        explicit Server(const Endpoint& endpoint) :
            address(endpoint)
        {
        }

    private:
        Endpoint address; ///< Server address for this incarnation.
    };

    /// A listen server or dedicated host. Only the context owner can manage admission.
    class FOUNDRY_API LocalServer final : public Server
    {
    public:
        /// @copydoc Server::IsLocal
        bool IsLocal() const noexcept override
        {
            return true;
        }

        /// @return Connected guests, borrowed until the next connection change.
        std::span<const std::shared_ptr<const RemoteClient>> GetClients() const noexcept;

        /// @param packet One update for every remote client.
        /// @param via Explicit protocol or None to use the default.
        /// @return Number of clients that accepted the update.
        std::size_t Broadcast(const Packet& packet, Transport via = Transport::None) const;

    private:
        friend class detail::TransportHost;
        /// @param endpoint Active listening address.
        /// @param host Network driver that owns the roster.
        LocalServer(const Endpoint& endpoint, std::weak_ptr<detail::TransportHost> host);

        std::weak_ptr<detail::TransportHost> transport; ///< Driver backing this server.
    };

    /// The remote host to which a local client has connected.
    class RemoteServer final : public Server
    {
    public:
        /// @param server Connection to the host.
        explicit RemoteServer(const Connection& server) :
            Server(server.GetEndpoint()),
            link(server)
        {
        }

        /// @copydoc Server::IsLocal
        bool IsLocal() const noexcept override
        {
            return false;
        }

        /// @return Link for sending to this host.
        const Connection& GetConnection() const noexcept
        {
            return link;
        }

    private:
        Connection link; ///< Remote host connection.
    };
}
