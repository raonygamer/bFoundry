#pragma once

#include <foundry/network/Connection.hpp>

namespace foundry::network
{
    /// The local player or one of a server's remote clients.
    class FOUNDRY_API Client
    {
    public:
        /// Destroys a client view without closing the underlying connection.
        virtual ~Client() = default;

        /// @return True for the player on this machine.
        virtual bool IsLocal() const noexcept = 0;

        /// @return Link to the server for a local client or to the guest for a remote one.
        const Connection& GetConnection() const noexcept
        {
            return link;
        }

        /// @param packet Application packet borrowed until serialized.
        /// @param via Optional explicit protocol.
        /// @return Whether this client's destination accepted the packet.
        Result Send(const Packet& packet, Transport via = Transport::None) const
        {
            return link.Send(packet, via);
        }

    protected:
        /// @param destination Connection for this client.
        explicit Client(const Connection& destination) :
            link(destination)
        {
        }

    private:
        Connection link; ///< Non-owning transport destination.
    };

    /// Own player, including a listen server's in-process player.
    class LocalClient final : public Client
    {
    public:
        /// @param server Link to the server.
        explicit LocalClient(const Connection& server) :
            Client(server)
        {
        }

        /// @copydoc Client::IsLocal
        bool IsLocal() const noexcept override
        {
            return true;
        }
    };

    /// One guest known to a local server.
    class RemoteClient final : public Client
    {
    public:
        /// @param guest Link to the guest.
        explicit RemoteClient(const Connection& guest) :
            Client(guest)
        {
        }

        /// @copydoc Client::IsLocal
        bool IsLocal() const noexcept override
        {
            return false;
        }
    };
}
