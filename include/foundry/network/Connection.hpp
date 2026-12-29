#pragma once

#include <foundry/network/Identity.hpp>
#include <foundry/network/Packet.hpp>
#include <foundry/network/Transport.hpp>

#include <memory>

namespace foundry::network
{
    namespace detail
    {
        class TransportHost;
    }

    /// A copyable destination bound to one connection. It never owns the socket.
    class FOUNDRY_API PacketSender
    {
    public:
        /// Serializes synchronously. A successful return means
        /// that the packet was accepted locally, without a delivery guarantee.
        /// @param packet Source borrowed during this call.
        /// @param via A single transport, or None for the configured default.
        /// @return Failure on disconnect, unavailable protocol, bad payload or backpressure.
        Result Send(const Packet& packet, Transport via = Transport::None) const;

        /// @return Protocols negotiated with this peer, or None after disconnect.
        Transport GetTransports() const noexcept;

        /// @return Verified remote key while this protected connection is open, otherwise no value.
        std::optional<Fingerprint> GetIdentity() const noexcept;

        /// @return Whether this exact connection remains usable.
        bool IsConnected() const noexcept
        {
            return GetTransports() != Transport::None;
        }

        /// @return Local connection serial. Reconnecting creates a new destination.
        std::uint64_t GetID() const noexcept
        {
            return peer;
        }

    protected:
        /// @param host Transport owner.
        /// @param id Unique peer serial within this owner.
        PacketSender(std::weak_ptr<detail::TransportHost> host, std::uint64_t id) noexcept;

    private:
        friend class NetworkRegistration;
        std::weak_ptr<detail::TransportHost> transport; ///< Expired on closure, independent of subsequent connections.
        std::uint64_t peer;                             ///< Target for this sender.
    };

    /// One peer, shared by both transports when present. Copy it to retain
    /// a safe reply destination after a listener returns.
    class FOUNDRY_API Connection final : public PacketSender
    {
    public:
        /// @return True for the host's in-process player.
        bool IsLocal() const noexcept
        {
            return GetID() == 0;
        }

        /// @return Endpoint at admission, still available in a disconnect callback.
        const Endpoint& GetEndpoint() const noexcept
        {
            return endpoint;
        }

    private:
        friend class detail::TransportHost;
        /// @param host Driver creating this connection.
        /// @param id Lifetime serial.
        /// @param remote Address at connection time.
        Connection(std::weak_ptr<detail::TransportHost> host, std::uint64_t id, Endpoint remote);

        Endpoint endpoint; ///< Numeric remote address.
    };
}
