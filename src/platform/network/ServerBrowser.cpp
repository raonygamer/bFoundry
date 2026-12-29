#include <foundry/network/ServerBrowser.hpp>
#include <foundry/network/detail/Protocol.hpp>

#include <asio/io_context.hpp>
#include <asio/ip/udp.hpp>

#include <random>

namespace foundry::network
{
    using detail::Probe;

    /// One nonblocking search, sharing a nonce across interfaces.
    class ServerBrowser::Socket
    {
    public:
        asio::io_context IO;                                       ///< Owns the socket service.
        asio::ip::udp::socket Queries = asio::ip::udp::socket(IO); ///< Replies return to the ephemeral port.
        Probe Request = {};                                        ///< Filters stale and foreign responses.
    };

    ServerBrowser::ServerBrowser(Identifier context) :
        socket(std::make_unique<Socket>())
    {
        std::random_device random;
        socket->Request = { context, (std::uint64_t(random()) << 32) | random() | 1 };
    }

    ServerBrowser::~ServerBrowser() = default;

    Result ServerBrowser::Query(const Endpoint& destination)
    {
        using UDP = asio::ip::udp;
        asio::error_code error;
        const auto address = asio::ip::make_address_v4(destination.Address, error);
        if (error || !destination.Port || !socket->Request.Context || destination.Address.find('\0') != std::string::npos || address.is_unspecified() || address.is_multicast())
            return std::unexpected(Error::InvalidEndpoint);
        auto& queries = socket->Queries;
        if (!queries.is_open())
        {
            queries.open(UDP::v4(), error);
            if (!error)
                queries.bind(UDP::endpoint(UDP::v4(), 0), error);
            if (!error)
                queries.non_blocking(true, error);
            if (error)
            {
                queries.close(error);
                return std::unexpected(Error::OpenFailed);
            }
        }
        if (address == asio::ip::address_v4::broadcast())
            queries.set_option(asio::socket_base::broadcast(true), error);
        const auto prefix = socket->Request.Encode(Probe::Query);
        constexpr std::array<std::uint8_t, MaxAdvertisement> Padding = {};
        const std::array<asio::const_buffer, 2> buffers = { asio::buffer(prefix), asio::buffer(Padding) };
        if (error || queries.send_to(buffers, UDP::endpoint(address, destination.Port), 0, error) != Probe::Size || error)
            return std::unexpected(Error::OpenFailed);
        return {};
    }

    bool ServerBrowser::Receive(Endpoint& address, Packet& packet)
    {
        auto& queries = socket->Queries;
        if (!queries.is_open())
            return false;
        std::array<std::uint8_t, Probe::Size + 1> input;
        for (unsigned attempt = 0; attempt < 16; ++attempt)
        {
            asio::ip::udp::endpoint origin;
            asio::error_code error;
            const auto count = queries.receive_from(asio::buffer(input), origin, 0, error);
            if (error)
                return false;
            const auto bytes = std::span(input).first(count);
            if (count > Probe::Size || Probe::Parse(bytes, Probe::Reply, socket->Request.Context) != socket->Request.Nonce)
                continue;
            const auto view = PacketView::Parse(bytes.subspan(Probe::Prefix));
            if (!view || !packet.Read(*view))
                continue;
            address = { origin.address().to_string(), origin.port() };
            return true;
        }
        return false;
    }
}
