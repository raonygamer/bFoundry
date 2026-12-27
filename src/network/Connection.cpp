#include <foundry/network/detail/TransportHost.hpp>

#include <utility>

namespace foundry::network
{
    PacketSender::PacketSender(std::weak_ptr<detail::TransportHost> host, std::uint64_t id) noexcept :
        transport(std::move(host)),
        peer(id)
    {
    }

    Result PacketSender::Send(const Packet& packet, Transport via) const
    {
        if (const auto owner = transport.lock())
            return owner->Send(peer, packet, via);
        return std::unexpected(Error::Closed);
    }

    std::optional<Fingerprint> PacketSender::GetIdentity() const noexcept
    {
        const auto owner = transport.lock();
        return owner ? owner->GetIdentity(peer) : std::nullopt;
    }

    Transport PacketSender::GetTransports() const noexcept
    {
        const auto owner = transport.lock();
        return owner ? owner->GetTransports(peer) : Transport::None;
    }

    Connection::Connection(std::weak_ptr<detail::TransportHost> host, std::uint64_t id, Endpoint remote) :
        PacketSender(std::move(host), id),
        endpoint(std::move(remote))
    {
    }

    LocalServer::LocalServer(const Endpoint& endpoint, std::weak_ptr<detail::TransportHost> host) :
        Server(endpoint),
        transport(std::move(host))
    {
    }

    std::span<const std::shared_ptr<const RemoteClient>> LocalServer::GetClients() const noexcept
    {
        if (const auto owner = transport.lock())
            return owner->GetClients();
        return {};
    }

    std::size_t LocalServer::Broadcast(const Packet& packet, Transport via) const
    {
        const auto owner = transport.lock();
        return owner ? owner->Broadcast(packet, via) : 0;
    }
}
