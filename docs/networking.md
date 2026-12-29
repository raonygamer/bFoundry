# Network contexts

A mod owns a named context. Other mods discover it, inspect its local properties, subscribe to packets and send through the peers it already has. A context can exist before a lobby opens and survive several connections. The provider alone chooses when to listen, connect, disconnect a guest or close the endpoint.

Include [foundry/Network.hpp](../include/foundry/Network.hpp) and [foundry/Runtime.hpp](../include/foundry/Runtime.hpp). Link `bFoundry::SDK`. Standalone Asio is private to bFoundry. Registration opens no socket and starts no thread.

## Names and lifetime

The loader supplies `context.Self`. Pass the original object by reference when registering or subscribing. Copies carry the same strings but have no loader lifetime.

* A manifest namespace of `courier` and a local name of `session` give `courier:session`.
* `context.Self.Identify("session")` and `foundry::Identifier("courier:session")` give the same 64-bit code. The second expression works at compile time. Use `FOUNDRY_MOD_NAMESPACE` in the owning mod's source.
* Both parts use 1 to 64 lowercase ASCII letters, digits and single internal underscores, starting with a letter. Invalid names produce zero. Registration rejects duplicates and conflicting names. IDs use FNV-1a on the exact qualified bytes, independent of installation order.
* `NetworkRegistration` is the move-only owner. Keep it until the session should disappear. `NetworkContext` is a copyable weak view. Closing sockets preserves the registration. Resetting the registration revokes its views and listeners. Reusing the name cannot revive an old view.
* `Subscription` is also move-only. Hold it for as long as the callback should run. It is safe to reset it inside the callback. Subscriptions made during delivery start with the next message. The loader revokes network subscriptions and registrations after Stop and on failed startup.
* Operate on the title thread, or in Start and Stop while the loader owns the lifecycle. Marshal requests from audio or worker threads to the title thread. The runtime polls ready operations once per title frame. Sockets, framing, decoding and callbacks never require a separate mod thread.

## A provider

This example uses a manifest namespace of `courier`. Store `Session` in mod state. Call `Open(context.Self, true, {})` to host on loopback at an assigned port, or pass `false` and the host's numeric address and port to join. Read the assigned port with `Owner.GetContext().GetServer()->GetEndpoint().Port` after Listen succeeds.

```cpp
#include <foundry/Network.hpp>
#include <foundry/Runtime.hpp>

namespace courier
{
    namespace net = foundry::network;

    inline constexpr foundry::Identifier SessionService("example:session");
    inline constexpr foundry::Identifier Campaign("example:campaign");

    struct Chat final : net::PacketOf<Chat>
    {
        static constexpr std::string_view Name = "courier:chat";
        std::string Text;

        bool WritePayload(Writer& writer) const override
        {
            return writer.Write(Text, 512);
        }

        bool ReadPayload(Reader& reader) override
        {
            return reader.Read(Text, 512);
        }
    };

    struct Session
    {
        net::NetworkRegistration Owner;
        net::Subscription Messages;
        net::Subscription Peers;
        std::string LastMessage;
        std::optional<net::Error> SendError;

        net::Result Open(const foundry::ModIdentity& self, bool host, net::Endpoint address)
        {
            auto& registry = foundry::GetRuntime().GetNetworkContexts();
            auto registration = registry.Register(self, "session", {
                .Capabilities = net::Transport::Both,
                .DefaultTransport = net::Transport::TCP,
                .Services = { SessionService },
            });
            if (!registration)
                return std::unexpected(registration.error());

            auto room = registration->GetContext();
            auto messages = room.GetPacketListener().Register<Chat>(self, [this](const Chat& message)
            {
                LastMessage = message.Text;
            });
            if (!messages)
                return std::unexpected(messages.error());

            auto peers = room.GetConnectionListener().Subscribe(self, [this](const net::ConnectionEvent& event)
            {
                if (event.IsConnected())
                {
                    Chat greeting;
                    greeting.Text = "Hello";
                    if (auto sent = event.Peer.Send(greeting); !sent)
                        SendError = sent.error();
                }
            });
            if (!peers)
                return std::unexpected(peers.error());

            auto opened = host ? registration->Listen(address, net::Transport::Both)
                               : registration->Connect(address, net::Transport::Both);
            if (!opened)
                return opened;
            Messages = std::move(*messages);
            Peers = std::move(*peers);
            Owner = std::move(*registration);
            return {};
        }
    };
}
```

Keep the object at a stable address while its handlers capture `this`. The example records a greeting locally and retains a failed send result, including `Error::QueueFull`. A successful Connect starts an attempt. Its terminal result arrives on the connection listener. The event's `Reason` is empty on admission and contains the cause on refusal, timeout or disconnect. If one listener disconnects a peer during admission, the other listeners still see the changes in order. Use `event.Peer.IsConnected()` to check whether the link remains usable. `Describe(error)` supplies diagnostic text.

Use a literal qualified name in a shared packet declaration. A macro from the importing mod would give the packet a different namespace. In a packet private to one mod, `FOUNDRY_MOD_NAMESPACE ":chat"` is convenient.

## A consumer

A mod can use a shared service identifier without depending on the provider's library. Both agree on the service and property keys. Typed listeners can include a shared packet declaration or define their own reader for the same wire layout.

```cpp
namespace example
{
    namespace net = foundry::network;
    constexpr foundry::Identifier Service("example:session");
    constexpr foundry::Identifier Campaign("example:campaign");

    bool InCampaign()
    {
        auto& registry = foundry::GetRuntime().GetNetworkContexts();
        const auto room = registry.FindService(Service);
        const auto properties = room.GetProperties();
        const auto* active = properties ? properties->Get<bool>(Campaign) : nullptr;
        return active && *active;
    }
}
```

The provider publishes a local snapshot with `net::NetworkProperties data;`, `data.Values[Campaign] = true;` and `Owner.Update(std::move(data));`. Boolean, signed and unsigned 64-bit integers, double, string and owned bytes are supported. Old snapshots stay valid. Nothing in this map is transmitted automatically. Use packets for data that should cross the network.

`FindService` returns an empty view when zero or several providers match. `GetContexts(service)` lists candidates. `GetContext("courier:session")` requests one specific provider. If load order is unknown, subscribe to lifecycle events and check the existing registry too.

| Notification | Where to subscribe | Meaning |
| --- | --- | --- |
| `NetworkContextCreated` | `GetRuntime().GetEvents()` | The context can be queried. Its endpoint may still be closed. |
| `NetworkContextUpdated` | Same event bus | Local properties changed. |
| `NetworkContextRemoved` | Same event bus | The old view is invalid. The event retains its ID. |
| `ConnectionEvent` | `room.GetConnectionListener()` | A logical peer joined, left or failed to connect. |
| Raw packet | `room.GetPacketListener().Subscribe(self, handler)` | A framed application packet arrived, including an unknown type or revision. |
| Typed packet | `room.GetPacketListener().Subscribe<Chat>(self, handler)` | The matching packet decoder accepted the payload. |

Keep event bus subscriptions separately and release them in Stop. Each raw handler receives `(const PacketView&, const Connection&, Transport)`. Typed handlers take the decoded packet and can omit the last one or two arguments. The owning mod's `Register<Chat>` checks its namespace. A subscribing mod uses `Subscribe<Chat>` with the same qualified declaration. Handlers using the same C++ type and revision share a single decode. Private types in separate libraries decode the same bytes independently. One mod may bind only one C++ type per packet name and revision. Packet references and borrowed strings expire when the callback returns. Copy a `Connection` to retain a reply destination.

## Endpoints and delivery

* The default policy permits UDP only. Select TCP only, or explicitly enable `Transport::Both` and select a single default transport. Omitting the protocol when opening selects just that default. Only an explicit `Both` binds or connects both paths.
* The default address is IPv4 loopback. Numeric IPv4 and IPv6 are supported. A listening port of zero asks the OS for a port. Supply a specific interface address to listen on a LAN.
* A dual server accepts TCP, UDP and dual guests. A dual guest must establish both paths. The server assigns an association token over TCP and verifies the returning UDP endpoint. Two clients behind one address still have separate connections.
* `GetServer()` returns the local or remote server. `GetLocalServer()` exposes the admitted remote clients and Broadcast. `GetLocalClient()` returns the player's client, including the host's in-process player. Set Listen's third argument to true for a dedicated server. The local player is excluded from the remote roster and broadcasts.
* Send through a client or the received connection. Explicit protocol requests fail when that protocol is unavailable. A default send uses the peer's sole protocol or the context's configured preference for a dual peer. Broadcast serializes once, skips incompatible peers and reports how many sends were accepted.
* Packet type is a little-endian 64-bit identifier followed by a little-endian 16-bit revision. The base packet writes these fields. Override only the payload methods. `PacketOf<Chat, 2>` changes the revision. The reader rejects out-of-bounds fields and trailing data. For strings supply a byte limit on both sides. [BinaryReader](../include/foundry/io/BinaryReader.hpp) and [BinaryWriter](../include/foundry/io/BinaryWriter.hpp) also work on other streams with the same operations.
* TCP carries a 32-bit little-endian length and up to 65,535 application bytes. UDP carries one 64-bit association token and defaults to 1,200 application bytes. Both limits include the ten-byte packet header. Zero is reserved for control traffic. TCP queues at most 256 KiB per peer. UDP sends are nonblocking and unreliable. The local player queues at most 96 packets and 256 KiB for the next poll.
* By default the transport is plaintext. Use it only with trusted peers. Set `NetworkSecurity` at registration to require authenticated sessions or to restrict addresses. The context owner validates every request and decides which gameplay actions a player may take.

## Identity and protected connections

Supply a `NetworkSecurity` as the fifth argument to `Register`. The policy applies to every open and reconnect on that registration. A listener without an identity sends plaintext. For a local room, `{ .LANOnly = true }` limits addresses to IPv4 private ranges, IPv6 unique-local addresses, loopback and link-local addresses. A wildcard bind checks each incoming source. These ranges can include VPNs and routed peers. Use protection whenever those peers are untrusted.

```cpp
auto identity = net::NetworkIdentity::Profile(self.Namespace);
if (!identity)
    return std::unexpected(identity.error());
net::NetworkSecurity security;
security.Local = *identity;
if (!host)
{
    security.ExpectedServer = net::Fingerprint::Parse(serverPin);
    if (!security.ExpectedServer)
        return std::unexpected(net::Error::Identity);
}
auto registration = registry.Register(self, "session", options, {}, security);
```

`Profile` creates a P-256 key in the user's private bRunner settings folder on first use. Keep this file private. A corrupt file fails to open. `Open` accepts an explicit private path and `Generate` creates a session-only identity. The host shares `identity->GetFingerprint().Text()` with its address over a trusted channel. The client must pin the complete SHA-256 fingerprint of the server's public key. A listener omits `ExpectedServer`. A protected listener rejects plaintext listing requests, and a failed handshake never falls back to plaintext.

Mbed TLS negotiates TLS 1.3 on TCP and DTLS 1.2 on UDP. TCP-only and UDP-only clients prove possession of their keys during the certificate handshake. A dual client authenticates on TCP first. Its DTLS credentials come from the completed TLS session using the [TLS exporter](https://www.rfc-editor.org/rfc/rfc8446.html#section-7.5) and a fresh routing nonce. Protected UDP accepts at most 16,384 application bytes per record. Leave room for the eight-byte routing prefix and DTLS overhead. Peers can still drop or reorder UDP packets.

For invitation-only connections, set `security.Token` to a fresh `net::AccessToken::Generate()` value on the listener and to `net::AccessToken::Parse(text)` on a guest. Both operations return an optional value. **Abort on failure.** Leaving it empty means any authenticated key can connect. Send the token only through a trusted private channel, together with the server pin. Only the encrypted transport handshake sees this token. It never reaches a packet listener. Replace the registration with a new token to revoke outstanding invitations.

Read `connection.GetIdentity()` during connection and packet callbacks. It returns the verified public key fingerprint for a live protected connection and no value after disconnect. A key identifies a credential. Players can create new ones. Validate grants and game commands on the server, and grant privileges only to authorized identities. Treat all installed native mods as trusted code. They share the process and can observe application packets on the context.

## Datagram budgets and discovery

Pass `DatagramOptions{ .MaxPacketSize = 1400 }` as the fourth argument to `Register` to change the UDP budget. The same limit applies to sending, receiving, broadcasts and local delivery. Inspect it with `GetMaxUDPPacket()`. Choose a value that fits the network path. Larger datagrams may fragment. Hosts and guests must agree on an application size they can both receive.

A listening server can call `registration.Advertise(&packet)` to answer IPv4 queries on its UDP port. A listing holds up to 256 serialized bytes. The server copies it once and keeps it until replacement, withdrawal with `Advertise(nullptr)` or close. A `ServerBrowser` constructed with the context identifier sends `Query(endpoint)` and reads replies with `Receive(source, packet)`. A search uses no client slots. Treat listings as untrusted and verify compatibility over the connection before joining.

## Verification

Build `brunner-tests` and run `brunner-tests --filter foundry-network`. The suites exercise real loopback peers, stream fragmentation, malformed inputs, concurrent TCP and UDP, ownership, unload and reconnect. The `foundry-identifier` and `foundry-binary-packet` suites cover identifiers and the wire codec separately.
