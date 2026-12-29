#pragma once

#include <foundry/network/NetworkContext.hpp>
#include <foundry/network/PacketReceiver.hpp>

namespace foundry::network::detail
{
    /// Parameters for a single incarnation of an endpoint.
    struct OpenOptions
    {
        Identifier ContextID;              ///< Both endpoints must name the same context.
        Endpoint Address;                  ///< Numeric bind or destination address.
        Transport Protocols;               ///< Protocols to open.
        Transport Preferred;               ///< Default for dual-protocol peers.
        std::size_t MaxClients;            ///< Includes handshakes.
        std::chrono::milliseconds Timeout; ///< Silence deadline.
        bool Listen;                       ///< Local host or outbound guest.
        DatagramOptions Datagrams;         ///< UDP application limits.
        bool Dedicated;                    ///< Skip the in-process player.
        NetworkSecurity Security = {};     ///< Registration-owned credentials and address constraints.
    };

    /// Boundary between context lifetimes and the platform's socket driver.
    /// Kept alive through callbacks. Connection handles hold weak references only.
    class FOUNDRY_API TransportHost : public std::enable_shared_from_this<TransportHost>
    {
    public:
        /// Releases sockets and cancels pending completions.
        virtual ~TransportHost() = default;
        /// @param options Validated context policy.
        /// @param receiver Existing packet and connection listeners.
        /// @return Bound endpoint or connection attempt, or a startup error.
        static std::expected<std::shared_ptr<TransportHost>, Error> Open(const OpenOptions& options, std::shared_ptr<PacketReceiver> receiver);
        /// Drains a bounded amount of ready work without waiting.
        void Poll();
        /// Stops the endpoint and invalidates every peer.
        virtual void Close() noexcept = 0;
        /// @copydoc NetworkRegistration::Advertise
        Result Advertise(const Packet* packet);
        /// @param id Remote client of this server.
        /// @return False for an unknown or local peer.
        virtual bool Disconnect(std::uint64_t id) = 0;
        /// @param id Peer serial.
        /// @param packet Payload to serialize synchronously.
        /// @param via Explicit protocol or default.
        /// @return Whether the packet was accepted locally.
        Result Send(std::uint64_t id, const Packet& packet, Transport via);
        /// @param packet Shared update.
        /// @param via Desired protocol or default.
        /// @return Number of remote clients reached.
        std::size_t Broadcast(const Packet& packet, Transport via);
        /// @param id Local peer serial.
        /// @return Established protocols or None.
        virtual Transport GetTransports(std::uint64_t id) const noexcept = 0;
        /// @param id Local peer serial.
        /// @return Authenticated peer public key for an established link.
        virtual std::optional<Fingerprint> GetIdentity(std::uint64_t id) const noexcept = 0;

        /// @return Status of this endpoint.
        NetworkState GetState() const noexcept
        {
            return state;
        }

        /// @return Active protocols.
        Transport GetProtocols() const noexcept
        {
            return state == NetworkState::Closed ? Transport::None : options.Protocols;
        }

        /// @return Server view when active.
        std::shared_ptr<const Server> GetServer() const noexcept
        {
            return server;
        }

        /// @return Local player when present.
        std::shared_ptr<const LocalClient> GetLocalClient() const noexcept
        {
            return local;
        }

        /// @return Roster borrowed until a connection changes.
        std::span<const std::shared_ptr<const RemoteClient>> GetClients() const noexcept
        {
            return clients;
        }

    protected:
        /// @param config Validated policy for this endpoint.
        /// @param incoming Context receiver for peer and packet notifications.
        TransportHost(const OpenOptions& config, std::shared_ptr<PacketReceiver> incoming);
        /// @param id Endpoint-local serial.
        /// @param remote Numeric peer address.
        /// @return Reply handle scoped to this driver.
        Connection MakeConnection(std::uint64_t id, Endpoint remote);
        /// @param endpoint Bound address, including the assigned port.
        void SetLocalServer(const Endpoint& endpoint);

        std::vector<std::uint8_t> listing;                        ///< Pre-encoded discovery response, empty by default.
        OpenOptions options;                                      ///< Policy of this driver generation.
        std::shared_ptr<PacketReceiver> receiver;                 ///< Synchronous context dispatch.
        NetworkState state = NetworkState::Closed;                ///< Current endpoint state.
        std::shared_ptr<const Server> server;                     ///< Remote host or local server.
        std::shared_ptr<const LocalClient> local;                 ///< Optional in-process player.
        std::vector<std::shared_ptr<const RemoteClient>> clients; ///< Admitted remote clients.

    private:
        /// Byte offsets remain valid as the staging buffer grows.
        struct LocalFrame
        {
            std::size_t Offset; ///< Start within the batch.
            std::size_t Size;   ///< Serialized application size.
            Transport Via;      ///< Selected transport for the in-process client.
        };

        /// Alternates between the receive and send sides each poll.
        struct LocalBatch
        {
            std::vector<LocalFrame> Frames; ///< Frame order within the batch.
            std::vector<std::uint8_t> Data; ///< Storage reused across deliveries.
        };

        /// Drains ready platform socket operations.
        virtual void PollSockets() = 0;
        /// @param id Remote peer serial.
        /// @param bytes Serialized application packet.
        /// @param via One negotiated protocol.
        /// @return Success, backpressure, invalid size or lost connection.
        virtual Result Transmit(std::uint64_t id, std::span<const std::uint8_t> bytes, Transport via) = 0;
        /// @param available Peer protocols.
        /// @param via Explicit choice or None.
        /// @return Single usable transport, otherwise None.
        Transport Select(Transport available, Transport via) const noexcept;
        /// @param packet Source borrowed through serialization.
        /// @param limit Maximum allowed packet size.
        /// @return Reusable byte view, empty on failure.
        std::span<const std::uint8_t> Encode(const Packet& packet, std::size_t limit);
        /// @param bytes Complete application frame.
        /// @param via Selected transport.
        /// @return Success or local queue backpressure.
        Result Loopback(std::span<const std::uint8_t> bytes, Transport via);

        std::vector<std::uint8_t> output; ///< Shared encoding scratch space, allocated on first use.
        bool encoding = false;            ///< Prevent a nested writer from overwriting the buffer.
        LocalBatch pending;               ///< Frames for the next poll.
        LocalBatch delivering;            ///< Stable storage while handlers run.
    };
}
