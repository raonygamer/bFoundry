#pragma once

#include <foundry/Network.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/network/NetworkService.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <thread>

/// Loopback fixtures shared by the transport and authentication suites.
namespace foundry::network::testing
{
    using namespace std::chrono_literals;

    inline constexpr ModIdentity Owner = { "courier", "test", "courier" }; ///< Same mod loaded independently on each machine.

    /// Tests the full usable payload and strict per-protocol size limits.
    struct Message final : PacketOf<Message>
    {
        static constexpr std::string_view Name = "courier:message"; ///< Same wire code on every machine.
        std::string Text;                                           ///< Contents include the sending client's test ID.
        mutable unsigned Writes = 0;                                ///< Counts serializations of one broadcast.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader& reader) override
        {
            return reader.Read(Text, MaxTCPPacket);
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer& writer) const override
        {
            ++Writes;
            return writer.Write(Text, MaxTCPPacket);
        }
    };

    /// Retained observation of a temporary callback.
    struct Delivery
    {
        std::string Text;  ///< Received body.
        Connection Source; ///< Copyable reply handle.
        Transport Via;     ///< Actual path.
    };

    /// Independent service standing in for one title process.
    struct Node
    {
        events::EventBus Events;              ///< Lifecycle notifications.
        NetworkService Service;               ///< Actual Asio service.
        NetworkRegistration Registration;     ///< Sole endpoint owner.
        NetworkContext Room;                  ///< Ordinary SDK view.
        std::vector<Delivery> Received;       ///< Ordered deliveries.
        std::vector<ConnectionEvent> Changes; ///< Logical connection events.
        Subscription Messages;                ///< Packet subscription.
        Subscription Connections;             ///< Connection subscription.

        /// @param protocols Configured capabilities.
        /// @param name Local context name.
        /// @param capacity Maximum pending and admitted peers.
        /// @param datagrams UDP bounds for this context.
        /// @param security Peer identity, server pin and address policy.
        explicit Node(Transport protocols, std::string_view name = "test", std::size_t capacity = 8, DatagramOptions datagrams = {}, NetworkSecurity security = {}) :
            Service(Events)
        {
            if (!Service.Attach(Owner))
                throw std::runtime_error("Failed to register test mod");
            Registration = Service.GetContexts().Register(Owner, name, {
                                                                           .Capabilities = protocols,
                                                                           .DefaultTransport = protocols == Transport::Both ? Transport::TCP : protocols,
                                                                           .MaxClients = capacity,
                                                                           .Timeout = 1500ms,
                                                                       },
                                                          datagrams, std::move(security))
                               .value();
            Room = Registration.GetContext();
            Messages = Room.GetPacketListener().Register<Message>(Owner, [&](const Message& message, const Connection& source, Transport via)
            {
                Received.push_back({ message.Text, source, via });
            }).value();
            Connections = Room.GetConnectionListener().Subscribe(Owner, [&](const ConnectionEvent& event)
            {
                Changes.push_back(event);
            }).value();
        }

        /// @return Negotiated guest-to-host connection.
        Connection GetLink() const
        {
            const auto client = Room.GetLocalClient();
            if (!client || !client->GetConnection().IsConnected())
                throw std::runtime_error("Missing the established local client");
            return client->GetConnection();
        }
    };

    /// @tparam Predicate Completion condition.
    /// @param nodes Independent reactors to advance.
    /// @param done Observed result.
    /// @param failure Diagnosis on timeout.
    template <typename Predicate>
    void Until(std::initializer_list<Node*> nodes, Predicate done, const char* failure)
    {
        const auto deadline = std::chrono::steady_clock::now() + 3500ms;
        for (;;)
        {
            for (Node* node : nodes)
                node->Service.Poll();
            if (done())
                return;
            if (std::chrono::steady_clock::now() >= deadline)
                throw std::runtime_error(failure);
            std::this_thread::sleep_for(1ms);
        }
    }
}
