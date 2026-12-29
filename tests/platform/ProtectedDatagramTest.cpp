#include "../network/Nodes.hpp"

#include <asio/io_context.hpp>
#include <asio/ip/udp.hpp>

namespace
{
    using namespace foundry::network;
    using namespace foundry::network::testing;
    using UDP = asio::ip::udp; ///< Test-only loopback relay sockets.

    /// Models the loss of the first DTLS flight, a damaged datagram, and duplicates.
    /// Both endpoints are native bFoundry nodes with independent credentials.
    class Wire
    {
    public:
        /// @param port Loopback-only test server.
        explicit Wire(std::uint16_t port) :
            server(asio::ip::address_v4::loopback(), port)
        {
            socket.non_blocking(true);
        }

        /// @return Local test endpoint.
        Endpoint GetEndpoint() const
        {
            return { "127.0.0.1", socket.local_endpoint().port() };
        }

        /// @param payload Text to check for accidental cleartext delivery during application traffic.
        void Poll(std::string_view payload = {})
        {
            std::array<std::uint8_t, 2048> buffer;
            asio::error_code error;
            UDP::endpoint from;
            for (int i = 0; i < 32; ++i)
            {
                const auto length = socket.receive_from(asio::buffer(buffer), from, 0, error);
                if (error == asio::error::would_block || error == asio::error::try_again)
                    return;
                if (error || !length || length >= buffer.size() || !from.address().is_loopback())
                    throw std::runtime_error("Unexpected test datagram");
                const auto record = asio::buffer(buffer.data(), length);
                if (from == server)
                {
                    socket.send_to(record, guest);
                    continue;
                }
                guest = from;
                if (!lost)
                {
                    lost = true;
                    continue;
                }
                if (!payload.empty())
                {
                    if (!std::ranges::search(std::span(buffer).first(length), payload).empty())
                        throw std::runtime_error("Unprotected message on a DTLS connection");
                    buffer[length - 1] ^= 1;
                    socket.send_to(record, server);
                    buffer[length - 1] ^= 1;
                    socket.send_to(record, server);
                }
                socket.send_to(record, server);
            }
        }

    private:
        asio::io_context io;                                                          ///< No background traffic.
        UDP::socket socket{ io, UDP::endpoint(asio::ip::address_v4::loopback(), 0) }; ///< Test hop.
        UDP::endpoint server;                                                         ///< Listener.
        UDP::endpoint guest;                                                          ///< Learned from the test client's first message.
        bool lost = false;                                                            ///< Drop one packet during setup.
    };

    /// @return Zero after retransmission and exactly-once dispatch of valid records.
    int Run()
    {
        const auto key = NetworkIdentity::Generate().value();
        Node host(Transport::UDP, "test", 1, {}, { .Local = key });
        Node guest(Transport::UDP, "test", 1, {}, { .Local = NetworkIdentity::Generate().value(), .ExpectedServer = key.GetFingerprint() });
        if (!host.Registration.Listen())
            throw std::runtime_error("Failed to open test server");
        Wire wire(host.Room.GetServer()->GetEndpoint().Port);
        if (!guest.Registration.Connect(wire.GetEndpoint()))
            throw std::runtime_error("Failed to start DTLS through loopback relay");
        Until({ &host, &guest }, [&]
        {
            wire.Poll();
            return guest.Room.GetState() == NetworkState::Connected;
        }, "DTLS failed to recover from initial loss");
        Message message;
        message.Text = "application payload protected by the test channel";
        for (unsigned index = 0; index < 3; ++index)
        {
            message.Text.push_back('!');
            if (!guest.GetLink().Send(message))
                throw std::runtime_error("Unable to send application data after loss");
            Until({ &host, &guest }, [&]
            {
                wire.Poll(message.Text);
                return host.Received.size() > index;
            }, "Lost valid authenticated message");
            if (host.Received.size() != index + 1 || host.Received.back().Text != message.Text)
                throw std::runtime_error("Unexpected duplicate or altered packet");
        }
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Verify record protection on an unreliable path.
}
