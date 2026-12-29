#include <foundry/events/EventBus.hpp>
#include <foundry/network/NetworkService.hpp>
#include <foundry/network/detail/Protocol.hpp>
#include <runner/tests/Suite.hpp>

#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/ip/udp.hpp>
#include <asio/read.hpp>
#include <asio/write.hpp>

#include <chrono>
#include <stdexcept>
#include <thread>

namespace
{
    using namespace foundry::network;
    using namespace foundry::network::detail;
    using namespace std::chrono_literals;
    using TCP = asio::ip::tcp; ///< Independent raw stream peer.
    using UDP = asio::ip::udp; ///< Independent raw datagram peer.

    constexpr foundry::ModIdentity Self = { "tester", "test-id", "tester" }; ///< Test host.
    constexpr foundry::Identifier Lobby("tester:lobby");                     ///< Expected protocol context.

    /// @tparam Predicate Completion condition.
    /// @param service Network runtime to pump.
    /// @param done True once the expected socket effect is visible.
    template <typename Predicate>
    void Poll(NetworkService& service, Predicate done)
    {
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        do
        {
            service.Poll();
            if (done())
                return;
            std::this_thread::sleep_for(1ms);
        }
        while (std::chrono::steady_clock::now() < deadline);
        throw std::runtime_error("No response to raw network frame");
    }

    /// @param socket Connected peer.
    /// @param bytes One or more raw fragments.
    void Write(TCP::socket& socket, std::span<const std::uint8_t> bytes)
    {
        asio::write(socket, asio::buffer(bytes.data(), bytes.size()));
    }

    /// @param socket Connected UDP socket.
    /// @param bytes One raw datagram.
    void Send(UDP::socket& socket, std::span<const std::uint8_t> bytes)
    {
        socket.send(asio::buffer(bytes.data(), bytes.size()));
    }

    /// @param service Independent host.
    /// @param socket UDP sender expecting a control datagram.
    /// @param expected Expected handshake step.
    /// @return Verified control.
    Control Response(NetworkService& service, UDP::socket& socket, Command expected)
    {
        Poll(service, [&]
        {
            return socket.available() != 0;
        });
        std::array<std::uint8_t, Control::Size + 1> buffer;
        const auto count = socket.receive(asio::buffer(buffer));
        const auto message = Control::Parse(std::span(buffer).first(count));
        if (!message || message->Action != expected || message->Context != Lobby)
            throw std::runtime_error("Bad handshake response");
        return *message;
    }

    /// Reject invalid sizes before allocating the payload. Test fragmented,
    /// consecutive and malformed frames without using the SDK sender.
    void Streams()
    {
        foundry::events::EventBus events;
        NetworkService host(events);
        host.Attach(Self);
        auto owner = host.GetContexts().Register(Self, "lobby", { .Capabilities = Transport::TCP }).value();
        if (!owner.Listen({}, Transport::TCP, true))
            throw std::runtime_error("Could not start raw TCP test");
        const auto room = owner.GetContext();
        const auto server = room.GetLocalServer();
        unsigned frames = 0;
        auto observe = room.GetPacketListener().Subscribe(Self, [&](const PacketView& view, const Connection&, Transport via)
        {
            if (via == Transport::TCP && view.Type.Value == 23 && view.Version == 1 && view.GetPayload().empty())
                ++frames;
        }).value();
        asio::io_context io;
        TCP::socket socket(io);
        socket.connect({ asio::ip::address_v4::loopback(), server->GetEndpoint().Port });
        socket.set_option(TCP::no_delay(true));
        constexpr std::array<std::uint8_t, 4> Header = { 36, 0, 0, 0 };
        const Control hello = { Command::Hello, Transport::TCP, Lobby, 317, 0 };
        const auto wire = hello.Encode();
        Write(socket, std::span(Header).first(2));
        host.Poll();
        Write(socket, std::span(Header).last(2));
        Write(socket, std::span(wire).first(20));
        host.Poll();
        if (!server->GetClients().empty())
            throw std::runtime_error("Partial handshake admitted a peer");
        Write(socket, std::span(wire).subspan(20));
        Poll(host, [&]
        {
            return socket.available() >= 40;
        });
        std::array<std::uint8_t, 40> reply;
        asio::read(socket, asio::buffer(reply));
        const auto response = Control::Parse(std::span(reply).subspan(4));
        if (FrameQueue::GetLength(std::span(reply).first(4)) != 36 || !response || response->Action != Command::Ready ||
            response->Attempt != 317 || server->GetClients().size() != 1)
            throw std::runtime_error("Invalid TCP header or admission");
        constexpr std::array<std::uint8_t, 14> PacketBytes = { 10, 0, 0, 0, 23, 0, 0, 0, 0, 0, 0, 0, 1, 0 };
        Write(socket, std::span(PacketBytes).first(7));
        host.Poll();
        if (frames)
            throw std::runtime_error("TCP delivered a partial packet");
        Write(socket, std::span(PacketBytes).subspan(7));
        Write(socket, PacketBytes);
        constexpr std::array<std::uint8_t, 4> Oversized = { 0, 0, 1, 0 };
        Write(socket, Oversized);
        Poll(host, [&]
        {
            return server->GetClients().empty();
        });
        if (frames != 2 || room.GetState() != NetworkState::Listening)
            throw std::runtime_error("Stream desynchronized or malformed length stopped the server");
    }

    /// Duplicated controls, wrong endpoints and oversized UDP cannot enter the packet path.
    void Datagrams()
    {
        foundry::events::EventBus events;
        NetworkService host(events);
        host.Attach(Self);
        auto owner = host.GetContexts().Register(Self, "lobby", { .MaxClients = 1 }).value();
        if (!owner.Listen())
            throw std::runtime_error("Could not start raw UDP test");
        const auto room = owner.GetContext();
        const auto server = room.GetLocalServer();
        unsigned received = 0;
        auto observe = room.GetPacketListener().Subscribe(Self, [&](const PacketView&, const Connection&, Transport)
        {
            ++received;
        }).value();
        asio::io_context io;
        const UDP::endpoint target(asio::ip::address_v4::loopback(), server->GetEndpoint().Port);
        UDP::socket socket(io, UDP::v4());
        UDP::socket other(io, UDP::v4());
        socket.connect(target);
        other.connect(target);
        const Control hello = { Command::Hello, Transport::UDP, Lobby, 812, 0 };
        const auto wire = hello.Encode();
        Send(socket, std::span(wire).first(35));
        auto bad = wire;
        bad[8] = 255;
        Send(socket, bad);
        Send(socket, wire);
        const auto challenge = Response(host, socket, Command::Challenge);
        Send(socket, wire);
        const auto retry = Response(host, socket, Command::Challenge);
        if (!challenge.Token || challenge.Token != retry.Token || !server->GetClients().empty())
            throw std::runtime_error("Duplicate hello consumed capacity or admitted a client");
        const Control confirm = { Command::Confirm, Transport::UDP, Lobby, hello.Attempt, challenge.Token };
        Send(other, confirm.Encode());
        host.Poll();
        if (!server->GetClients().empty())
            throw std::runtime_error("UDP endpoint changed during handshake");
        Send(socket, confirm.Encode());
        Response(host, socket, Command::Ready);
        Send(socket, confirm.Encode());
        Response(host, socket, Command::Ready);
        if (server->GetClients().size() != 1)
            throw std::runtime_error("Repeated confirmations changed the number of clients");
        std::array<std::uint8_t, DatagramOptions{}.MaxPacketSize + 20> input = {};
        auto stream = foundry::io::MemoryStream::Writable(input);
        Packet::Writer writer(stream);
        writer.Write(challenge.Token);
        writer.Write(std::uint64_t(23));
        writer.Write(std::uint16_t(1));
        Send(other, stream.GetBytes());
        Send(socket, input);
        Send(socket, std::span(input).first(17));
        Send(socket, stream.GetBytes());
        const Control close = { Command::Goodbye, Transport::UDP, Lobby, hello.Attempt, challenge.Token };
        Send(socket, close.Encode());
        Poll(host, [&]
        {
            return server->GetClients().empty();
        });
        if (received != 1)
            throw std::runtime_error("UDP accepted an invalid, truncated or foreign packet");
    }

    /// @return Zero when both independent raw peers passed.
    int Run()
    {
        Streams();
        Datagrams();
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Transport boundary tests independent of the public sender.
}
