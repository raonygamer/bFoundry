#include <foundry/network/detail/TransportHost.hpp>

#include <foundry/Logger.hpp>
#include <foundry/network/detail/Protocol.hpp>

#include <utility>

namespace foundry::network::detail
{
    TransportHost::TransportHost(const OpenOptions& config, std::shared_ptr<PacketReceiver> incoming) :
        options(config),
        receiver(std::move(incoming))
    {
    }

    Connection TransportHost::MakeConnection(std::uint64_t id, Endpoint remote)
    {
        return Connection(weak_from_this(), id, std::move(remote));
    }

    void TransportHost::SetLocalServer(const Endpoint& endpoint)
    {
        server = std::shared_ptr<const LocalServer>(new LocalServer(endpoint, weak_from_this()));
    }

    void TransportHost::Poll()
    {
        if (!pending.Frames.empty())
        {
            // A reply can only enter the next batch, never recurse into this one.
            std::swap(delivering, pending);
            const auto client = local;
            for (const auto& frame : delivering.Frames)
            {
                if (!client || state != NetworkState::Listening)
                    break;
                const auto bytes = std::span(delivering.Data).subspan(frame.Offset, frame.Size);
                if (const auto view = PacketView::Parse(bytes))
                    receiver->Receive(*view, client->GetConnection(), frame.Via);
            }
            delivering.Frames.clear();
            delivering.Data.clear();
        }
        if (state != NetworkState::Closed)
            PollSockets();
    }

    Result TransportHost::Loopback(std::span<const std::uint8_t> bytes, Transport via)
    {
        constexpr std::size_t MaxFrames = 96;
        if (pending.Data.size() + bytes.size() > FrameQueue::Limit || pending.Frames.size() >= MaxFrames)
            return std::unexpected(Error::QueueFull);
        pending.Frames.push_back({ pending.Data.size(), bytes.size(), via });
        pending.Data.insert(pending.Data.end(), bytes.begin(), bytes.end());
        return {};
    }

    Transport TransportHost::Select(Transport available, Transport via) const noexcept
    {
        if (via == Transport::None)
            return available == Transport::Both ? options.Preferred : available;
        if (via == Transport::Both || !Supports(available, via))
            return Transport::None;
        return via;
    }

    std::span<const std::uint8_t> TransportHost::Encode(const Packet& packet, std::size_t limit)
    {
        if (encoding)
            return {};
        if (output.size() < limit)
            output.resize(limit);
        encoding = true;
        auto stream = io::MemoryStream::Writable(std::span(output).first(limit));
        Packet::Writer writer(stream);
        bool success = false;
        try
        {
            success = packet.Write(writer);
        }
        catch (...)
        {
            Logger::Error("network: packet encoder threw");
        }
        encoding = false;
        if (!success)
            return {};
        return stream.GetBytes();
    }

    Result TransportHost::Advertise(const Packet* packet)
    {
        if (!Supports(options.Protocols, Transport::UDP))
            return std::unexpected(Error::UnsupportedTransport);
        if (!packet)
        {
            listing.clear();
            return {};
        }
        if (options.Security.Local)
            return std::unexpected(Error::Restricted);
        const auto bytes = Encode(*packet, MaxAdvertisement);
        if (bytes.empty())
            return std::unexpected(Error::EncodingFailed);
        listing.assign(bytes.begin(), bytes.end());
        return {};
    }

    Result TransportHost::Send(std::uint64_t id, const Packet& packet, Transport via)
    {
        const auto available = GetTransports(id);
        if (available == Transport::None)
            return std::unexpected(Error::Closed);
        const auto protocol = Select(available, via);
        if (protocol == Transport::None)
            return std::unexpected(Error::UnsupportedTransport);
        const auto bytes = Encode(packet, protocol == Transport::UDP ? options.Datagrams.MaxPacketSize : MaxTCPPacket);
        if (bytes.empty())
            return std::unexpected(Error::EncodingFailed);
        if (state == NetworkState::Closed)
            return std::unexpected(Error::Closed);
        return id ? Transmit(id, bytes, protocol) : Loopback(bytes, protocol);
    }

    std::size_t TransportHost::Broadcast(const Packet& packet, Transport via)
    {
        if (state != NetworkState::Listening || clients.empty() || via == Transport::Both ||
            (via != Transport::None && !Supports(options.Protocols, via)))
            return 0;
        const bool udpOnly = via == Transport::UDP || options.Protocols == Transport::UDP;
        const auto bytes = Encode(packet, udpOnly ? options.Datagrams.MaxPacketSize : MaxTCPPacket);
        if (bytes.empty())
            return 0;
        std::size_t accepted = 0;
        for (const auto& client : clients)
        {
            const auto id = client->GetConnection().GetID();
            const auto protocol = Select(GetTransports(id), via);
            if (protocol != Transport::None && Transmit(id, bytes, protocol))
                ++accepted;
        }
        return accepted;
    }
}
