#include <foundry/Network.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/network/NetworkService.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <thread>

namespace
{
    using namespace foundry;
    using namespace foundry::network;
    using namespace std::chrono_literals;

    constexpr ModIdentity Owner = { "courier", "test", "courier" }; ///< Same mod loaded independently on each machine.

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
        explicit Node(Transport protocols, std::string_view name = "test", std::size_t capacity = 8, DatagramOptions datagrams = {}) :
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
                                                          datagrams)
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

    /// @param protocol One transport, never a fallback to the other.
    void TestSingle(Transport protocol)
    {
        Node host(protocol);
        Node guest(protocol);
        if (!host.Registration.Listen({}, Transport::None, true) || host.Room.GetLocalClient())
            throw std::runtime_error("Dedicated server requested an in-process player");
        const auto server = host.Room.GetLocalServer();
        if (!server || !server->IsLocal() || !server->GetEndpoint().Port ||
            !guest.Registration.Connect(server->GetEndpoint()))
            throw std::runtime_error("Failed to connect over loopback");
        Until({ &host, &guest }, [&]
        {
            return guest.Room.GetState() == NetworkState::Connected;
        }, "Single-protocol connection timed out");
        const auto peer = guest.GetLink();
        if (server->GetClients().size() != 1 || guest.Room.GetServer()->IsLocal() || guest.Room.GetLocalServer() ||
            peer.GetTransports() != protocol || host.Changes.size() != 1 || guest.Changes.size() != 1)
            throw std::runtime_error("Wrong peer count or endpoint role");
        const auto other = protocol == Transport::TCP ? Transport::UDP : Transport::TCP;
        Message message;
        message.Text = "payload";
        if (peer.Send(message, other) || peer.Send(message, Transport::Both) || !peer.Send(message))
            throw std::runtime_error("Explicit transport or single-protocol default ignored");
        Until({ &host, &guest }, [&]
        {
            return !host.Received.empty();
        }, "Single-protocol payload lost");
        if (host.Received.front().Text != message.Text || host.Received.front().Via != protocol ||
            !host.Received.front().Source.Send(message))
            throw std::runtime_error("Reply through a copied connection failed");
        Until({ &host, &guest }, [&]
        {
            return !guest.Received.empty();
        }, "Single-protocol reply lost");
        if (guest.Received.front().Text != message.Text || guest.Received.front().Via != protocol)
            throw std::runtime_error("Reply used a different transport");
        const auto remote = server->GetClients().front();
        if (host.Registration.Disconnect(peer) || !host.Registration.Disconnect(remote->GetConnection()))
            throw std::runtime_error("Failed to enforce connection ownership");
        Until({ &host, &guest }, [&]
        {
            return guest.Room.GetState() == NetworkState::Closed;
        }, "Server disconnect did not reach guest");
        if (peer.IsConnected() || peer.Send(message) || remote->GetConnection().IsConnected() ||
            host.Changes.size() != 2 || guest.Changes.size() != 2 || !guest.Changes.back().Reason ||
            !server->GetClients().empty() || !guest.Registration.Connect(server->GetEndpoint()))
            throw std::runtime_error("Bad disconnect state or failed reconnect");
        Until({ &host, &guest }, [&]
        {
            return guest.Room.GetState() == NetworkState::Connected;
        }, "Reconnect timed out");
        if (peer.Send(message) || remote->Send(message) || !guest.GetLink().IsConnected())
            throw std::runtime_error("Stale connection reached a replacement peer");
        guest.Registration.Close();
        Until({ &host }, [&]
        {
            return server->GetClients().empty();
        }, "Client close did not reach server");
    }

    /// Pairs more than one UDP source on one IP with the right TCP streams.
    void TestSimultaneous()
    {
        Node host(Transport::Both);
        Node first(Transport::Both);
        Node second(Transport::Both);
        Node third(Transport::UDP);
        if (!host.Registration.Listen({}, Transport::Both))
            throw std::runtime_error("Failed to open dual server");
        const auto server = host.Room.GetLocalServer();
        const auto address = server->GetEndpoint();
        if (!first.Registration.Connect(address, Transport::Both) || !second.Registration.Connect(address, Transport::Both) ||
            !third.Registration.Connect(address))
            throw std::runtime_error("Mixed admission failed");
        const auto machines = { &host, &first, &second, &third };
        Until(machines, [&]
        {
            return first.Room.GetState() == NetworkState::Connected && second.Room.GetState() == NetworkState::Connected &&
                   third.Room.GetState() == NetworkState::Connected;
        }, "Mixed-protocol handshake timed out");
        if (server->GetClients().size() != 3 || host.Changes.size() != 3 || first.GetLink().GetTransports() != Transport::Both ||
            second.GetLink().GetTransports() != Transport::Both || third.GetLink().GetTransports() != Transport::UDP)
            throw std::runtime_error("Both transports must share a single logical peer");
        Message message;
        for (const auto& [client, body] : { std::pair(&first, "first"), std::pair(&second, "second") })
        {
            message.Text = body;
            if (!client->GetLink().Send(message) || !client->GetLink().Send(message, Transport::UDP))
                throw std::runtime_error("Could not send over both paths");
        }
        Until(machines, [&]
        {
            return host.Received.size() == 4;
        }, "Missing paired delivery");
        for (const auto& entry : host.Received)
        {
            if (std::ranges::count_if(host.Received, [&](const Delivery& other)
            {
                return entry.Text == other.Text && entry.Source.GetID() == other.Source.GetID() && entry.Via != other.Via;
            }) != 1)
                throw std::runtime_error("Two clients on one IP got crossed UDP paths");
            message.Text = entry.Text;
            const auto reply = entry.Via == Transport::TCP ? Transport::UDP : Transport::TCP;
            if (!entry.Source.Send(message, reply))
                throw std::runtime_error("Cross-protocol reply failed");
        }
        Until(machines, [&]
        {
            return first.Received.size() == 2 && second.Received.size() == 2;
        }, "Cross-protocol reply lost");
        for (const auto& entry : first.Received)
            if (entry.Text != "first")
                throw std::runtime_error("First received second's data");
        for (const auto& entry : second.Received)
            if (entry.Text != "second")
                throw std::runtime_error("Second received first's data");
        Message broadcast;
        broadcast.Text = "team";
        if (server->Broadcast(broadcast, Transport::TCP) != 2 || broadcast.Writes != 1 ||
            server->Broadcast(broadcast, Transport::UDP) != 3 || broadcast.Writes != 2)
            throw std::runtime_error("Broadcast widened protocols or encoded per peer");
        Until(machines, [&]
        {
            return first.Received.size() == 4 && second.Received.size() == 4 && third.Received.size() == 1;
        }, "Broadcast lost recipients");
        const auto peer = first.GetLink();
        message.Text.assign(DatagramOptions{}.MaxPacketSize - PacketView::HeaderSize - 2, 'x');
        if (!peer.Send(message, Transport::UDP))
            throw std::runtime_error("Exact maximum UDP datagram rejected");
        message.Text.push_back('x');
        const auto oversized = peer.Send(message, Transport::UDP);
        if (oversized || oversized.error() != Error::EncodingFailed)
            throw std::runtime_error("Oversized UDP payload silently switched protocols");
        message.Text.assign(MaxTCPPacket - PacketView::HeaderSize - 3, 't');
        for (int count = 0; count < 3; ++count)
            if (!peer.Send(message, Transport::TCP))
                throw std::runtime_error("Maximum-size TCP frame rejected too early");
        const auto full = peer.Send(message, Transport::TCP);
        if (full || full.error() != Error::QueueFull)
            throw std::runtime_error("TCP queue did not apply bounded backpressure");
        Until(machines, [&]
        {
            return host.Received.size() == 8;
        }, "Large frames were truncated or lost");
        if (std::ranges::count(host.Received, message.Text, &Delivery::Text) != 3)
            throw std::runtime_error("Partial TCP frame crossed a message boundary");
        for (unsigned i = 0; i < 200; ++i)
        {
            message.Text = std::to_string(i);
            if (!peer.Send(message, Transport::TCP))
                throw std::runtime_error("Queue did not recover after backpressure");
        }
        Until(machines, [&]
        {
            return host.Received.size() == 208;
        }, "Ordered stream burst lost messages");
        for (unsigned i = 0; i < 200; ++i)
            if (host.Received[i + 8].Text != std::to_string(i))
                throw std::runtime_error("TCP message order changed");
    }

    /// A failed dual bind must release the first socket. A callback is allowed
    /// to close an endpoint and initiate a new generation during the same poll.
    void TestReopen()
    {
        Node occupied(Transport::UDP);
        Node host(Transport::Both);
        Node client(Transport::Both);
        if (!occupied.Registration.Listen())
            throw std::runtime_error("Could not reserve the UDP port");
        const auto address = occupied.Room.GetServer()->GetEndpoint();
        const auto refused = host.Registration.Listen(address, Transport::Both);
        if (refused || refused.error() != Error::OpenFailed || host.Room.GetTransports() != Transport::None ||
            !host.Registration.Listen(address, Transport::TCP))
            throw std::runtime_error("Failed dual bind leaked the TCP socket");
        occupied.Registration.Close();
        host.Registration.Close();
        if (!host.Registration.Listen({}, Transport::Both))
            throw std::runtime_error("Could not reopen a closed host");

        const auto target = host.Room.GetServer()->GetEndpoint();
        unsigned joins = 0;
        bool reopened = false;
        auto nested = client.Room.GetConnectionListener().Subscribe(Owner, [&](const ConnectionEvent& event)
        {
            if (event.IsConnected() && ++joins == 1)
            {
                client.Registration.Close();
                reopened = client.Registration.Connect(target, Transport::Both).has_value();
            }
        }).value();
        std::vector<bool> order;
        auto observer = client.Room.GetConnectionListener().Subscribe(Owner, [&](const ConnectionEvent& event)
        {
            order.push_back(event.IsConnected());
        }).value();
        if (!client.Registration.Connect(target, Transport::Both))
            throw std::runtime_error("Could not connect before reentrant close");
        Until({ &host, &client }, [&]
        {
            return joins == 2 && host.Room.GetLocalServer()->GetClients().size() == 1;
        }, "Reopening an endpoint inside its own callback failed");
        const std::vector<bool> expected = { true, false, true };
        if (order != expected)
            throw std::runtime_error("Later observers received disconnect before admission");
        if (!reopened || client.Changes.size() != 3 || client.Changes.front().Peer.IsConnected() ||
            client.Changes[1].Reason != Error::Stopped || !client.Changes[2].Peer.IsConnected())
            throw std::runtime_error("Endpoint replacement reused a stale connection");
        if (occupied.Registration.Listen(target))
            throw std::runtime_error("Second live server bound the UDP port");
#if !defined(_WIN32)
        Node duplicate(Transport::TCP);
        if (duplicate.Registration.Listen(target))
            throw std::runtime_error("Second live listener bound the TCP port");
        host.Registration.Close();
        Until({ &client }, [&]
        {
            return client.Room.GetState() == NetworkState::Closed;
        }, "Peer did not observe server shutdown");
        if (!host.Registration.Listen(target, Transport::Both))
            throw std::runtime_error("Server could not reclaim its own port after an active close");
#endif
    }

    /// Exercises policy defaults, separate protocols, refusal and timeout.
    void TestFailure()
    {
        Node host(Transport::Both);
        Node guest(Transport::UDP);
        Node wrong(Transport::TCP, "other");
        if (host.Registration.Listen({ "invalid.address", 0 }) || !host.Registration.Listen() || host.Room.GetTransports() != Transport::TCP || host.Room.GetDefaultTransport() != Transport::TCP)
            throw std::runtime_error("Default selection opened unintended protocols");
        const auto address = host.Room.GetServer()->GetEndpoint();
        if (!guest.Registration.Listen(address) || !wrong.Registration.Connect(address))
            throw std::runtime_error("TCP unexpectedly reserved the UDP port");
        Until({ &host, &wrong }, [&]
        {
            return !wrong.Changes.empty();
        }, "Mismatched context was never rejected");
        if (!wrong.Changes.back().Reason || !host.Changes.empty() || !host.Room.GetLocalServer()->GetClients().empty())
            throw std::runtime_error("Admitted a guest for the wrong context");
        Node pending(Transport::UDP);
        if (!pending.Registration.Connect(address))
            throw std::runtime_error("Could not begin timeout check");
        Node activeHost(Transport::Both);
        Node activeGuest(Transport::Both);
        if (!activeHost.Registration.Listen({}, Transport::Both) ||
            !activeGuest.Registration.Connect(activeHost.Room.GetServer()->GetEndpoint(), Transport::Both))
            throw std::runtime_error("Could not begin heartbeat check");
        const auto begin = std::chrono::steady_clock::now();
        Until({ &pending, &activeGuest, &activeHost }, [&]
        {
            return !pending.Changes.empty() && std::chrono::steady_clock::now() - begin >= 1800ms;
        }, "Silent host did not time out");
        if (activeGuest.Room.GetState() != NetworkState::Connected || activeHost.Room.GetLocalServer()->GetClients().size() != 1)
            throw std::runtime_error("Quiet connections expired despite heartbeats");
        if (pending.Changes.front().Reason != Error::TimedOut || pending.Room.GetServer())
            throw std::runtime_error("Incorrect terminal state after timeout");
    }

    /// Tests independent registration policies in both directions over real UDP.
    void TestDatagramPolicy()
    {
        Node host(Transport::UDP, "custom", 2, { .MaxPacketSize = 1400 });
        Node guest(Transport::UDP, "custom", 2, { .MaxPacketSize = 1450 });
        auto& registry = host.Service.GetContexts();
        if (registry.Register(Owner, "small", {}, { PacketView::HeaderSize - 1 }) ||
            registry.Register(Owner, "large", {}, { MaxUDPPacket + 1 }) || host.Room.GetMaxUDPPacket() != 1400 ||
            !host.Registration.Listen() || !guest.Registration.Connect(host.Room.GetServer()->GetEndpoint()))
            throw std::runtime_error("Invalid UDP budget handling");
        Until({ &host, &guest }, [&]
        {
            return guest.Room.GetState() == NetworkState::Connected;
        }, "Custom size connection failed");
        Message packet;
        packet.Text.assign(1401 - PacketView::HeaderSize - 2, 'x');
        if (!guest.GetLink().Send(packet) || host.Room.GetLocalServer()->Broadcast(packet) || host.Room.GetLocalClient()->Send(packet))
            throw std::runtime_error("Send budget differs across routes");
        packet.Text.pop_back();
        if (!guest.GetLink().Send(packet) || host.Room.GetLocalServer()->Broadcast(packet) != 1)
            throw std::runtime_error("Configured maximum rejected");
        Until({ &host, &guest }, [&]
        {
            return !host.Received.empty() && !guest.Received.empty();
        }, "Custom size packet lost");
        if (host.Received.size() != 1 || host.Received.front().Text != packet.Text || guest.Received.front().Text != packet.Text)
            throw std::runtime_error("Receiver exceeded its UDP budget");
    }

    /// Checks same-port discovery without a handshake, connected dispatch or roster entry.
    void TestDiscovery()
    {
        Node host(Transport::Both);
        ServerBrowser browser(host.Room.GetID());
        ServerBrowser other(Identifier("courier:other"));
        Message listing, incoming;
        listing.Text = "Session";
        Endpoint from;
        if (!host.Registration.Listen({}, Transport::Both, true))
            throw std::runtime_error("Cannot start discovery host");
        const auto address = host.Room.GetLocalServer()->GetEndpoint();
        if (!browser.Query(address))
            throw std::runtime_error("Could not query unlisted host");
        host.Service.Poll();
        if (browser.Receive(from, incoming) || !host.Registration.Advertise(&listing) || !other.Query(address) || !browser.Query(address))
            throw std::runtime_error("Discovery must be opt-in");
        Until({ &host }, [&]
        {
            return browser.Receive(from, incoming);
        }, "No discovery reply");
        if (from.Port != address.Port || from.Address != address.Address || incoming.Text != listing.Text || listing.Writes != 1 ||
            other.Receive(from, incoming) || !host.Received.empty() || !host.Changes.empty() || !host.Room.GetLocalServer()->GetClients().empty())
            throw std::runtime_error("Discovery escaped its context or consumed a client");
        listing.Text.resize(MaxAdvertisement);
        if (host.Registration.Advertise(&listing) || !host.Registration.Advertise(nullptr) || !browser.Query(address))
            throw std::runtime_error("Invalid listing accepted or valid withdrawal failed");
        host.Service.Poll();
        if (browser.Receive(from, incoming))
            throw std::runtime_error("Answered after withdrawing listing");
    }

    /// @return Zero after actual TCP, UDP and dual-protocol traffic.
    int Run()
    {
        TestDatagramPolicy();
        TestDiscovery();
        TestSingle(Transport::TCP);
        TestSingle(Transport::UDP);
        TestSimultaneous();
        TestReopen();
        TestFailure();
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< End-to-end transport contract.
}
