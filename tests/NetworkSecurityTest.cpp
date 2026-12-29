#include "network/Nodes.hpp"

#include <fstream>

namespace
{
    using namespace foundry;
    using namespace foundry::network;
    using namespace foundry::network::testing;
    using namespace std::chrono_literals;

    /// @return An independent local credential or a diagnostic if provider setup failed.
    NetworkIdentity Generate()
    {
        const auto identity = NetworkIdentity::Generate();
        if (!identity)
            throw std::runtime_error("Failed to issue an installation credential");
        return *identity;
    }

    /// A new certificate on the same key must keep the same advertised pin.
    void Identities()
    {
        const auto first = Generate().GetFingerprint();
        const auto text = first.Text();
        const auto token = AccessToken::Generate().value();
        auto other = token;
        other.Bytes.back() ^= 1;
        if (!token.Matches(AccessToken::Parse(token.Text()).value().Bytes) || token.Matches(other.Bytes) ||
            token.Matches(std::span(token.Bytes).first(15)) || AccessToken::Parse(std::string(32, '0')) ||
            AccessToken::Parse(token.Text() + "0") || AccessToken::Parse(std::string(32, 'x')))
            throw std::runtime_error("Invalid secret comparison");
        if (first == Generate().GetFingerprint() || text.size() != 64 || Fingerprint::Parse(text) != first ||
            Fingerprint::Parse(text + "0") || Fingerprint::Parse(text.substr(1)) || Fingerprint::Parse(std::string(64, '0')) ||
            Fingerprint::Parse(std::string(64, 'g')) || NetworkIdentity::Profile("../invalid"))
            throw std::runtime_error("Invalid installation identity handling");
        const auto file = std::filesystem::temp_directory_path() / ("bfoundry-key-" + text);
        const auto created = NetworkIdentity::Open(file);
        const auto loaded = NetworkIdentity::Open(file);
        if (!created || !loaded || created->GetFingerprint() != loaded->GetFingerprint())
            throw std::runtime_error("Profile identity changed during reload");
        std::ofstream(file, std::ios::trunc) << "bad";
        const auto corrupt = NetworkIdentity::Open(file);
        const auto size = std::filesystem::file_size(file);
        if (!std::filesystem::remove(file) || corrupt || size != 3)
            throw std::runtime_error("Corrupt credential was silently replaced");
    }

    /// @param protocol One of the three independent connection modes.
    /// @param token Extra credential required on the invitation path.
    void RoundTrip(Transport protocol, std::optional<AccessToken> token)
    {
        const auto serverKey = Generate();
        const auto clientKey = Generate();
        Node host(protocol, "room", 2, {}, { .Local = serverKey, .Token = token });
        Node guest(protocol, "room", 2, {}, { .Local = clientKey, .ExpectedServer = serverKey.GetFingerprint(), .Token = token });
        if (!host.Registration.Listen({}, protocol, true) ||
            !guest.Registration.Connect(host.Room.GetLocalServer()->GetEndpoint(), protocol))
            throw std::runtime_error("Protected endpoint failed to open");
        Until({ &host, &guest }, [&]
        {
            return guest.Room.GetState() == NetworkState::Connected || !guest.Changes.empty();
        }, "Authentication timed out");
        if (guest.Room.GetState() != NetworkState::Connected || host.Changes.size() != 1 || guest.Changes.size() != 1)
            throw std::runtime_error("Secure handshake failed on transport " + std::to_string(static_cast<int>(protocol)));
        const auto link = guest.GetLink();
        if (link.GetIdentity() != serverKey.GetFingerprint() || link.GetTransports() != protocol)
            throw std::runtime_error("Missing pinned identity or negotiated connection");
        for (const auto via : { Transport::TCP, Transport::UDP })
        {
            if (!Supports(protocol, via))
                continue;
            Message message;
            const auto limit = via == Transport::UDP ? guest.Room.GetMaxUDPPacket() : MaxTCPPacket;
            const auto lengthBytes = via == Transport::UDP ? 2 : 3;
            message.Text.assign(limit - PacketView::HeaderSize - lengthBytes, 'v');
            const auto expected = host.Received.size() + 1;
            if (!link.Send(message, via))
                throw std::runtime_error("Protected payload at transport limit rejected");
            Until({ &host, &guest }, [&]
            {
                return host.Received.size() == expected;
            }, "Protected payload lost");
            const auto& delivery = host.Received.back();
            if (delivery.Text != message.Text || delivery.Via != via || delivery.Source.GetIdentity() != clientKey.GetFingerprint() ||
                !delivery.Source.Send(message, via))
                throw std::runtime_error("Client key or protected message did not match");
            Until({ &host, &guest }, [&]
            {
                return guest.Received.size() == expected;
            }, "Protected reply lost");
            if (guest.Received.back().Text != message.Text || guest.Received.back().Via != via)
                throw std::runtime_error("Bad protected reply");
        }
        guest.Registration.Close();
        if (link.IsConnected() || link.GetIdentity())
            throw std::runtime_error("Stale handle still authenticated");
    }

    /// @param protocol Transport under test.
    void Reject(Transport protocol)
    {
        const auto key = Generate();
        Node host(protocol, "room", 2, {}, { .Local = key });
        Node wrong(protocol, "room", 2, {}, { .Local = Generate(), .ExpectedServer = Generate().GetFingerprint() });
        Node plain(protocol, "room");
        Message listing;
        if (!host.Registration.Listen({}, protocol, true) || host.Registration.Advertise(&listing))
            throw std::runtime_error("Unexpected plaintext listing policy");
        const auto address = host.Room.GetLocalServer()->GetEndpoint();
        if (!wrong.Registration.Connect(address, protocol) || !plain.Registration.Connect(address, protocol))
            throw std::runtime_error("Unable to exercise invalid credentials");
        Until({ &host, &plain, &wrong }, [&]
        {
            return !wrong.Changes.empty() && !plain.Changes.empty();
        }, "Unverified connection survived handshake deadline");
        if (!host.Changes.empty() || wrong.Room.GetState() != NetworkState::Closed || plain.Room.GetState() != NetworkState::Closed ||
            !host.Room.GetLocalServer()->GetClients().empty())
            throw std::runtime_error("Admitted a client after a failed authentication");
    }

    /// @param protocol No transport may bypass an invitation requirement.
    void RejectToken(Transport protocol)
    {
        const auto key = Generate();
        const auto pin = key.GetFingerprint();
        Node host(protocol, "room", 2, {}, { .Local = key, .Token = AccessToken::Generate().value() });
        Node wrong(protocol, "room", 2, {}, { .Local = Generate(), .ExpectedServer = pin, .Token = AccessToken::Generate().value() });
        Node absent(protocol, "room", 2, {}, { .Local = Generate(), .ExpectedServer = pin });
        if (!host.Registration.Listen({}, protocol, true))
            throw std::runtime_error("Failed to create restricted listener");
        const auto server = host.Room.GetLocalServer();
        if (!wrong.Registration.Connect(server->GetEndpoint(), protocol) || !absent.Registration.Connect(server->GetEndpoint(), protocol))
            throw std::runtime_error("Failed to start denied connections");
        Until({ &host, &absent, &wrong }, [&]
        {
            return !absent.Changes.empty() && !wrong.Changes.empty();
        }, "Missing secret acceptance deadline");
        if (!host.Changes.empty() || !server->GetClients().empty() || !host.Received.empty() ||
            wrong.Room.GetState() != NetworkState::Closed || absent.Room.GetState() != NetworkState::Closed)
            throw std::runtime_error("Private guest reached the context without a valid token");
    }

    /// Check all protected clients sharing one UDP listener. A new connection
    /// must never inherit a departing guest's identity or datagram route.
    void FullRoom()
    {
        constexpr std::size_t Capacity = 8;
        const auto key = Generate();
        const auto token = AccessToken::Generate().value();
        Node host(Transport::Both, "large", Capacity, {}, { .Local = key, .Token = token });
        if (!host.Registration.Listen({}, Transport::Both, true))
            throw std::runtime_error("Secure server unavailable");
        const auto server = host.Room.GetLocalServer();
        std::array<std::unique_ptr<Node>, Capacity> guests;
        std::array<Fingerprint, Capacity> identities;
        for (std::size_t i = 0; i < guests.size(); ++i)
        {
            NetworkSecurity policy = { .Local = Generate(), .ExpectedServer = key.GetFingerprint(), .Token = token };
            identities[i] = policy.Local->GetFingerprint();
            guests[i] = std::make_unique<Node>(Transport::Both, "large", Capacity, DatagramOptions(), policy);
            if (!guests[i]->Registration.Connect(server->GetEndpoint(), Transport::Both))
                throw std::runtime_error("Unable to start simultaneous protected connections");
        }
        const auto advance = [&]
        {
            for (const auto& guest : guests)
                guest->Service.Poll();
        };
        Until({ &host }, [&]
        {
            advance();
            return std::ranges::all_of(guests, [](const auto& guest)
            {
                return guest->Room.GetState() == NetworkState::Connected;
            });
        }, "Concurrent secure admissions stalled");
        if (server->GetClients().size() != Capacity)
            throw std::runtime_error("Incomplete protected roster");
        for (std::size_t i = 0; i < guests.size(); ++i)
        {
            Message message;
            message.Text = identities[i].Text();
            const auto link = guests[i]->GetLink();
            if (!link.Send(message, Transport::TCP) || !link.Send(message, Transport::UDP))
                throw std::runtime_error("Unable to send through concurrent connections");
        }
        Until({ &host }, [&]
        {
            advance();
            return host.Received.size() == 2 * Capacity;
        }, "Concurrent delivery failed");
        for (const auto& delivery : host.Received)
        {
            const auto pin = delivery.Source.GetIdentity();
            if (!pin || pin->Text() != delivery.Text)
                throw std::runtime_error("Datagram was dispatched to a different authenticated peer");
        }
        const auto old = host.Received.front().Source;
        const auto id = old.GetIdentity();
        if (!host.Registration.Disconnect(old) || old.GetIdentity())
            throw std::runtime_error("Closing a connection left a live identity");
        const auto index = static_cast<std::size_t>(std::ranges::find(identities, *id) - identities.begin());
        auto& returning = *guests.at(index);
        returning.Registration.Close();
        if (!returning.Registration.Connect(server->GetEndpoint(), Transport::Both))
            throw std::runtime_error("Failed to reuse the released slot");
        Until({ &host }, [&]
        {
            advance();
            return returning.Room.GetState() == NetworkState::Connected;
        }, "Authenticated reconnect failed");
        if (server->GetClients().size() != Capacity || server->GetClients().back()->GetConnection().GetIdentity() != id || old.IsConnected())
            throw std::runtime_error("Stale connection revived across reconnect");
    }

    /// Endpoint restrictions take effect before connecting, including mapped addresses.
    void Scope()
    {
        for (const auto* address : { "127.0.0.1", "10.1.2.3", "172.16.1.1", "172.31.255.254", "192.168.0.1", "169.254.4.3", "::1", "fd01::1", "fe80::1" })
            if (!IsLANAddress(address))
                throw std::runtime_error("Private address rejected");
        Node local(Transport::Both, "lan", 2, {}, { .LANOnly = true });
        for (const auto* remote : { "203.0.113.1", "172.32.0.1", "192.169.0.1", "::ffff:127.0.0.1", "2001:db8::1" })
        {
            const auto status = local.Registration.Connect({ remote, 11000 }, Transport::Both);
            if (IsLANAddress(remote) || status || status.error() != Error::Restricted)
                throw std::runtime_error("LAN crossed an address scope");
        }
        if (local.Service.GetContexts().Register(Owner, "leak", {}, {}, { .Token = AccessToken::Generate().value() }) ||
            local.Service.GetContexts().Register(Owner, "zero", {}, {}, { .Local = Generate(), .Token = AccessToken() }))
            throw std::runtime_error("Allowed a token on a plaintext registration or a zero token");
        Node unpinned(Transport::TCP, "protected", 2, {}, { .Local = Generate() });
        if (unpinned.Registration.Connect({ "127.0.0.1", 11000 }))
            throw std::runtime_error("Protected connection allowed a missing server identity");
        Node oversize(Transport::UDP, "large", 2, { .MaxPacketSize = 16385 }, { .Local = Generate() });
        if (oversize.Registration.Listen())
            throw std::runtime_error("DTLS record limit ignored");
    }

    /// @return Zero for authenticated connections and closed failure paths.
    int Run()
    {
        Identities();
        Scope();
        FullRoom();
        for (const auto protocol : { Transport::TCP, Transport::UDP, Transport::Both })
        {
            RoundTrip(protocol, {});
            RoundTrip(protocol, AccessToken::Generate().value());
            RejectToken(protocol);
        }
        for (const auto protocol : { Transport::TCP, Transport::UDP, Transport::Both })
            Reject(protocol);
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Authentication and address policy.
}
