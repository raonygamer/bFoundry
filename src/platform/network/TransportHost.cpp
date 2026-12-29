#include <foundry/network/detail/TransportHost.hpp>

#include <foundry/Logger.hpp>
#include <foundry/network/detail/Protocol.hpp>

#include "Address.hpp"
#include "Stream.hpp"

#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/ip/udp.hpp>
#include <asio/ip/v6_only.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <map>
#include <utility>

namespace foundry::network::detail
{
    namespace
    {
        using TCP = asio::ip::tcp;                                              ///< Length-framed reliable stream.
        using UDP = asio::ip::udp;                                              ///< Datagram transport.
        using Clock = std::chrono::steady_clock;                                ///< Monotonic time unaffected by game pause and time scale.
        using Bytes = std::span<const std::uint8_t>;                            ///< Borrowed for synchronous consumption.
        constexpr std::size_t TokenSize = sizeof(std::uint64_t);                ///< UDP association prefix.
        constexpr std::size_t PrivateHello = Control::Size + AccessToken::Size; ///< Encrypted admission message with a bearer token.
        constexpr unsigned CompletionBudget = 96;                               ///< Bound work per context per title frame.

        /// @tparam Protocol TCP or UDP.
        /// @param address Numeric socket address.
        /// @return Public copy, materialized only at endpoint creation.
        template <typename Protocol>
        Endpoint DescribeEndpoint(const asio::ip::basic_endpoint<Protocol>& address)
        {
            return { address.address().to_string(), address.port() };
        }

        /// The two sockets of a dual-protocol client share exactly one peer.
        struct Peer
        {
            Connection Link;                          ///< Stable reply target.
            Transport Protocols;                      ///< Expected protocols, unknown until a new TCP guest says hello.
            std::unique_ptr<Stream> Reliable;         ///< Present only for a TCP link.
            std::unique_ptr<SecureChannel> Cipher;    ///< DTLS record state, if requested.
            std::optional<UDP::endpoint> Datagram;    ///< Confirmed path or challenge destination.
            std::uint64_t Attempt = 0;                ///< Client-selected connection attempt.
            std::uint64_t Token = 0;                  ///< Server-assigned association.
            bool Ready = false;                       ///< Disallows early application traffic.
            bool Closed = false;                      ///< Suppresses cancelled completions.
            Clock::time_point Started = Clock::now(); ///< Handshake deadline origin.
            Clock::time_point LastTCP = Started;      ///< Last valid TCP traffic.
            Clock::time_point LastUDP = Started;      ///< Last valid UDP traffic.
            Clock::time_point LastControl = Started;  ///< Retry or heartbeat time.

            /// @param connection Stable public handle.
            /// @param requested Protocols, or None before host negotiation.
            Peer(Connection connection, Transport requested) :
                Link(std::move(connection)),
                Protocols(requested)
            {
            }
        };

        using Link = std::shared_ptr<Peer>; ///< Pending completions keep buffers alive until cancellation.

        /// One nonblocking Asio reactor per open context. No network worker can
        /// enter mod code. Socket callbacks run only while the title polls.
        class SocketDriver final : public TransportHost
        {
        public:
            /// @param config Immutable owner policy.
            /// @param incoming Context receiver, independent of this connection's lifetime.
            SocketDriver(const OpenOptions& config, std::shared_ptr<PacketReceiver> incoming) :
                TransportHost(config, std::move(incoming)),
                io(1),
                acceptor(io),
                datagrams(io)
            {
            }

            /// Closes any endpoint left open by its owner.
            ~SocketDriver() override
            {
                Close();
            }

            /// @return Bound local server or started outbound connection.
            Result Start()
            {
                asio::error_code error;
                const auto& text = options.Address.Address;
                const auto address = asio::ip::make_address(text, error);
                if (error || text.find('\0') != std::string::npos || address.is_multicast() || (!options.Listen && address.is_unspecified()))
                    return std::unexpected(Error::InvalidEndpoint);
                if (options.Security.LANOnly && !address.is_unspecified() && !LocalAddress(address))
                    return std::unexpected(Error::Restricted);
                const auto& security = options.Security;
                if (security.Local && options.Listen == security.ExpectedServer.has_value())
                    return std::unexpected(Error::Identity);
                auto port = options.Address.Port;
                const bool tcp = Supports(options.Protocols, Transport::TCP);
                const bool udp = Supports(options.Protocols, Transport::UDP);
                if (security.Local && udp)
                {
                    if (options.Datagrams.MaxPacketSize > SecureChannel::Maximum)
                        return std::unexpected(Error::InvalidOptions);
                    if (options.Listen)
                    {
                        cookies = std::make_unique<Cookies>();
                        if (!cookies->Ready)
                            return std::unexpected(Error::Identity);
                    }
                }
                if (!BindSockets(address, port, tcp, udp))
                    return std::unexpected(Error::OpenFailed);
                if (udp)
                {
                    if (security.Local)
                    {
                        const auto size = std::max(PrivateHello, options.Datagrams.MaxPacketSize);
                        plain.resize(size + 1);
                        input.resize(TokenSize + std::max(SecureChannel::Handshake, size + SecureChannel::Overhead) + 1);
                    }
                    else
                        input.resize(std::max(Probe::Size, TokenSize + options.Datagrams.MaxPacketSize) + 1);
                    ReadDatagram();
                }

                if (options.Listen)
                {
                    state = NetworkState::Listening;
                    SetLocalServer({ address.to_string(), port });
                    if (!options.Dedicated)
                        local = std::make_shared<LocalClient>(MakeConnection(0, server->GetEndpoint()));
                    if (tcp)
                        Accept();
                }
                else
                {
                    state = NetworkState::Connecting;
                    const auto peer = Add(options.Address, options.Protocols);
                    peer->Attempt = Nonce();
                    if (!peer->Attempt)
                        return std::unexpected(Error::Identity);
                    server = std::make_shared<RemoteServer>(peer->Link);
                    local = std::make_shared<LocalClient>(peer->Link);
                    if (udp)
                        peer->Datagram.emplace(address, port);
                    if (tcp)
                    {
                        peer->Reliable = std::make_unique<Stream>(TCP::socket(io));
                        peer->Reliable->Socket.async_connect(TCP::endpoint(address, port), [this, peer](asio::error_code result)
                        {
                            if (peer->Closed)
                                return;
                            if (result || !OpenStream(peer))
                                Drop(peer, Error::Disconnected);
                        });
                    }
                    else if (!StartDatagram(peer))
                        return std::unexpected(Error::Authentication);
                }
                return {};
            }

            void PollSockets() override
            {
                if (io.stopped())
                    io.restart();
                for (unsigned count = 0; count < CompletionBudget && state != NetworkState::Closed; ++count)
                {
                    if (!io.poll_one())
                        break;
                }
                const auto now = Clock::now();
                if (state == NetworkState::Closed || now < nextCheck)
                    return;
                nextCheck = now + std::chrono::milliseconds(50);
                auto at = peers.begin();
                while (at != peers.end())
                {
                    const auto peer = at->second;
                    CheckDeadline(peer, now);
                    at = peers.upper_bound(peer->Link.GetID());
                }
            }

            void Close() noexcept override
            {
                if (state == NetworkState::Closed)
                    return;
                state = NetworkState::Closed;
                asio::error_code error;
                acceptor.close(error);
                while (!peers.empty())
                    Drop(peers.begin()->second, Error::Stopped);
                datagrams.close(error);
                local.reset();
                server.reset();
                io.stop();
            }

            bool Disconnect(std::uint64_t id) override
            {
                const auto found = peers.find(id);
                if (!options.Listen || found == peers.end() || !found->second->Ready)
                    return false;
                Drop(found->second, Error::Stopped);
                return true;
            }

            Transport GetTransports(std::uint64_t id) const noexcept override
            {
                if (state == NetworkState::Closed)
                    return Transport::None;
                if (!id && options.Listen && local)
                    return options.Protocols;
                const auto found = peers.find(id);
                return found != peers.end() && found->second->Ready ? found->second->Protocols : Transport::None;
            }

            std::optional<Fingerprint> GetIdentity(std::uint64_t id) const noexcept override
            {
                if (!options.Security.Local || state == NetworkState::Closed)
                    return std::nullopt;
                if (!id && options.Listen && local)
                    return options.Security.Local->GetFingerprint();
                const auto found = peers.find(id);
                if (found == peers.end() || !found->second->Ready)
                    return std::nullopt;
                const auto& peer = *found->second;
                const auto& channel = peer.Reliable ? peer.Reliable->Cipher : peer.Cipher;
                if (!channel || !channel->Ready())
                    return std::nullopt;
                return channel->Remote();
            }

        private:
            /// Reserve the TCP port without accepting connections until all requested sockets bind.
            /// @param address Local interface.
            /// @param port Requested port, updated to the actual TCP port.
            /// @return Whether the acceptor owns a numeric port.
            bool BindStream(const asio::ip::address& address, std::uint16_t& port)
            {
                asio::error_code error;
                const TCP::endpoint bind(address, port);
                acceptor.open(bind.protocol(), error);
#if !defined(_WIN32)
                // Rebind after an active close leaves accepted sockets in TIME_WAIT.
                // Windows SO_REUSEADDR also allows taking over a live listener.
                if (!error)
                    acceptor.set_option(TCP::acceptor::reuse_address(true), error);
#endif
                if (!error && address.is_v6())
                    acceptor.set_option(asio::ip::v6_only(true), error);
                if (!error)
                    acceptor.bind(bind, error);
                if (!error)
                    port = acceptor.local_endpoint(error).port();
                return !error;
            }

            /// @param address Local interface for servers, remote address family for clients.
            /// @param port Service port, or zero for an OS-selected port. Updated on a successful listen.
            /// @param tcp Whether to open TCP.
            /// @param udp Whether to open UDP.
            /// @return Whether every required socket is available on the same service port.
            bool BindSockets(const asio::ip::address& address, std::uint16_t& port, bool tcp, bool udp)
            {
                constexpr unsigned PortAttempts = 8; ///< Bound startup work when ephemeral ports overlap.
                const bool stream = options.Listen && tcp;
                const bool automatic = stream && udp && !port;
                asio::error_code error;
                for (unsigned attempt = 0; attempt < PortAttempts; ++attempt)
                {
                    if (stream && !BindStream(address, port))
                        return false;
                    if (udp)
                    {
                        const auto protocol = address.is_v6() ? UDP::v6() : UDP::v4();
                        datagrams.open(protocol, error);
                        if (!error && address.is_v6())
                            datagrams.set_option(asio::ip::v6_only(true), error);
                        if (error)
                            return false;
                        datagrams.bind(options.Listen ? UDP::endpoint(address, port) : UDP::endpoint(protocol, 0), error);
                        // TCP and UDP have independent ephemeral allocators. Only
                        // a port chosen by the OS may be replaced on a collision.
                        if (automatic && error == asio::error::address_in_use)
                        {
                            datagrams.close(error);
                            if (error)
                                return false;
                            acceptor.close(error);
                            if (error)
                                return false;
                            port = 0;
                            continue;
                        }
                        if (!error)
                            datagrams.non_blocking(true, error);
                        if (!error && options.Listen && !stream)
                            port = datagrams.local_endpoint(error).port();
                        if (error)
                            return false;
                    }
                    if (stream)
                        acceptor.listen(static_cast<int>(options.MaxClients), error);
                    return !error;
                }
                return false;
            }

            Result Transmit(std::uint64_t id, Bytes bytes, Transport via) override
            {
                const auto found = peers.find(id);
                if (found == peers.end() || !found->second->Ready)
                    return std::unexpected(Error::Closed);
                const auto& peer = found->second;
                if (via == Transport::TCP)
                    return Queue(peer, bytes);
                if (bytes.size() > options.Datagrams.MaxPacketSize)
                    return std::unexpected(Error::EncodingFailed);
                if (options.Security.Local)
                    return SendProtected(peer, bytes);
                std::array<std::uint8_t, TokenSize> header;
                auto stream = io::MemoryStream::Writable(header);
                Packet::Writer writer(stream);
                writer.Write(peer->Token);
                const std::array<asio::const_buffer, 2> buffers = { asio::buffer(header), asio::buffer(bytes.data(), bytes.size()) };
                asio::error_code error;
                datagrams.send_to(buffers, *peer->Datagram, 0, error);
                if (error == asio::error::would_block || error == asio::error::try_again || error == asio::error::no_buffer_space)
                    return std::unexpected(Error::QueueFull);
                if (error)
                    return std::unexpected(Error::Disconnected);
                return {};
            }

            /// @return Nonzero routing nonce, or zero on provider failure.
            std::uint64_t Nonce()
            {
                std::uint64_t value = 0;
                do
                {
                    if (!RandomBytes({ reinterpret_cast<std::uint8_t*>(&value), sizeof(value) }))
                        return 0;
                }
                while (!value || tokens.contains(value));
                return value;
            }

            /// @param address Numeric peer endpoint.
            /// @param requested Requested protocols, or None until TCP negotiation.
            /// @return A new, unadmitted peer.
            Link Add(Endpoint address, Transport requested)
            {
                const auto id = nextID++;
                auto peer = std::make_shared<Peer>(MakeConnection(id, std::move(address)), requested);
                peers.emplace(id, peer);
                return peer;
            }

            /// @param peer Newly negotiated connection.
            void Admit(const Link& peer)
            {
                if (peer->Ready || peer->Closed)
                    return;
                if (options.Security.Local && ((peer->Reliable && (!peer->Reliable->Cipher || !peer->Reliable->Cipher->Ready())) ||
                                               (Supports(peer->Protocols, Transport::UDP) && (!peer->Cipher || !peer->Cipher->Ready()))))
                {
                    Drop(peer, Error::Authentication);
                    return;
                }
                peer->Ready = true;
                peer->LastControl = peer->LastTCP = peer->LastUDP = Clock::now();
                if (options.Listen)
                    clients.push_back(std::make_shared<RemoteClient>(peer->Link));
                else
                    state = NetworkState::Connected;
                receiver->Notify({ peer->Link, std::nullopt });
            }

            /// @param peer Closing peer, kept alive through the callback.
            /// @param reason Terminal status for the registered listener.
            void Drop(Link peer, Error reason) noexcept
            {
                if (peer->Closed)
                    return;
                if (peer->Protocols == Transport::UDP && peer->Ready && reason == Error::Stopped)
                    SendControl(peer, Command::Goodbye, Transport::UDP);
                if (options.Security.Local && !peer->Ready && reason == Error::Disconnected)
                    reason = Error::Authentication;
                peer->Closed = true;
                asio::error_code error;
                if (peer->Reliable)
                    peer->Reliable->Socket.close(error);
                if (peer->Token)
                    tokens.erase(peer->Token);
                peers.erase(peer->Link.GetID());
                if (options.Listen)
                {
                    if (!peer->Ready)
                        return;
                    std::erase_if(clients, [&](const auto& client)
                    {
                        return client->GetConnection().GetID() == peer->Link.GetID();
                    });
                }
                else
                {
                    state = NetworkState::Closed;
                    datagrams.close(error);
                    local.reset();
                    server.reset();
                    io.stop();
                }
                try
                {
                    receiver->Notify({ peer->Link, reason });
                }
                catch (...)
                {
                    Logger::Error("network: disconnect listener threw");
                }
            }

            /// @param peer Pending or live peer.
            /// @param now Wall-clock deadline check.
            void CheckDeadline(const Link& peer, Clock::time_point now)
            {
                if (!peer->Ready)
                {
                    if (now - peer->Started >= options.Timeout)
                        Drop(peer, Error::TimedOut);
                    else if (peer->Cipher && !peer->Cipher->Ready())
                        AdvanceDatagram(peer);
                    else if (!options.Listen && peer->Datagram && now - peer->LastControl >= std::chrono::milliseconds(200))
                    {
                        if (peer->Token)
                            SendControl(peer, Command::Confirm, Transport::UDP);
                        else if (!peer->Reliable)
                            SendControl(peer, Command::Hello, Transport::UDP);
                    }
                    return;
                }
                if ((peer->Reliable && now - peer->LastTCP >= options.Timeout) ||
                    (peer->Datagram && now - peer->LastUDP >= options.Timeout))
                {
                    Drop(peer, Error::TimedOut);
                    return;
                }
                if (now - peer->LastControl >= options.Timeout / 3)
                {
                    if (peer->Reliable)
                        SendControl(peer, Command::Alive, Transport::TCP);
                    if (peer->Datagram)
                        SendControl(peer, Command::Alive, Transport::UDP);
                }
            }

            /// @param peer Current peer, possibly still handshaking.
            /// @param action Operation to send.
            /// @param via Established path or one currently under negotiation.
            /// @return Whether the control frame could be sent or queued.
            bool SendControl(const Link& peer, Command action, Transport via)
            {
                const Control message = { action, peer->Protocols, options.ContextID, peer->Attempt, peer->Token };
                const auto frame = message.Encode();
                std::array<std::uint8_t, PrivateHello> extended;
                Bytes bytes = frame;
                if (action == Command::Hello && options.Security.Token)
                {
                    std::ranges::copy(frame, extended.begin());
                    std::ranges::copy(options.Security.Token->Bytes, extended.begin() + Control::Size);
                    bytes = extended;
                }
                peer->LastControl = Clock::now();
                if (via == Transport::TCP)
                    return Queue(peer, bytes).has_value();
                if (options.Security.Local)
                    return SendProtected(peer, bytes).has_value();
                asio::error_code error;
                datagrams.send_to(asio::buffer(bytes.data(), bytes.size()), *peer->Datagram, 0, error);
                return !error;
            }

            /// Keeps a single accept outstanding. Admission also counts handshakes.
            void Accept()
            {
                acceptor.async_accept([this](asio::error_code error, TCP::socket socket)
                {
                    if (state != NetworkState::Listening)
                        return;
                    if (!error && peers.size() < options.MaxClients)
                    {
                        const auto remote = socket.remote_endpoint(error);
                        if (!error && (!options.Security.LANOnly || LocalAddress(remote.address())))
                        {
                            const auto peer = Add(DescribeEndpoint(remote), Transport::None);
                            peer->Reliable = std::make_unique<Stream>(std::move(socket));
                            if (!OpenStream(peer))
                                Drop(peer, Error::Disconnected);
                        }
                    }
                    Accept();
                });
            }

            /// @param peer Connected TCP socket.
            /// @return Whether the stream was configured for low-latency frames.
            bool OpenStream(const Link& peer)
            {
                asio::error_code error;
                peer->Reliable->Socket.set_option(TCP::no_delay(true), error);
                if (error)
                    return false;
                if (options.Security.Local)
                {
                    auto& stream = *peer->Reliable;
                    stream.Cipher = std::make_unique<SecureChannel>();
                    if (!stream.Cipher->Stream(options.Security, options.Listen, stream.Socket))
                        return false;
                    stream.Authenticate([this, peer](bool authenticated)
                    {
                        if (peer->Closed)
                            return;
                        if (authenticated)
                            StartFrames(peer);
                        else
                            Drop(peer, Error::Authentication);
                    });
                }
                else
                    StartFrames(peer);
                return true;
            }

            /// @param peer Stream whose transport layer is ready.
            void StartFrames(const Link& peer)
            {
                ReadPrefix(peer);
                if (!options.Listen && !SendControl(peer, Command::Hello, Transport::TCP))
                    Drop(peer, Error::Disconnected);
            }

            /// @param peer Connection that will own the submitted bytes.
            /// @param bytes Application or control frame.
            /// @return Queue admission or backpressure.
            Result Queue(const Link& peer, Bytes bytes)
            {
                if (!peer->Reliable->Output.Push(bytes))
                    return std::unexpected(Error::QueueFull);
                WriteStream(peer);
                return {};
            }

            /// @param peer Connection with queued stream data.
            void WriteStream(const Link& peer)
            {
                auto& stream = *peer->Reliable;
                const auto batch = stream.Output.Start();
                if (batch.empty())
                    return;
                stream.Write(batch, [this, peer](asio::error_code error, std::size_t)
                {
                    if (peer->Closed)
                        return;
                    if (error)
                    {
                        Drop(peer, Error::Disconnected);
                        return;
                    }
                    peer->Reliable->Output.Finish();
                    WriteStream(peer);
                });
            }

            /// @param peer Connection waiting for its next complete frame.
            void ReadPrefix(const Link& peer)
            {
                auto& stream = *peer->Reliable;
                stream.Read(stream.Prefix, [this, peer](asio::error_code error, std::size_t)
                {
                    if (peer->Closed)
                        return;
                    if (error)
                    {
                        Drop(peer, Error::Disconnected);
                        return;
                    }
                    const auto size = FrameQueue::GetLength(peer->Reliable->Prefix);
                    const auto required = options.Listen && !peer->Attempt && options.Security.Token ? PrivateHello : Control::Size;
                    if (!size || (!peer->Ready && size != required))
                    {
                        Drop(peer, Error::Protocol);
                        return;
                    }
                    ReadBody(peer, size);
                });
            }

            /// @param peer Stream owner.
            /// @param size Length validated before buffer growth.
            void ReadBody(const Link& peer, std::size_t size)
            {
                auto& stream = *peer->Reliable;
                stream.Input.resize(size);
                stream.Read(stream.Input, [this, peer](asio::error_code error, std::size_t)
                {
                    if (peer->Closed)
                        return;
                    if (error)
                    {
                        Drop(peer, Error::Disconnected);
                        return;
                    }
                    peer->LastTCP = Clock::now();
                    const Bytes bytes = peer->Reliable->Input;
                    if (const auto packet = PacketView::Parse(bytes); packet && peer->Ready)
                        receiver->Receive(*packet, peer->Link, Transport::TCP);
                    else if (!ReadControl(peer, bytes))
                    {
                        Drop(peer, Error::Protocol);
                        return;
                    }
                    if (!peer->Closed)
                        ReadPrefix(peer);
                });
            }

            /// @param bytes A decrypted control or a trusted plaintext control.
            /// @return Valid message after checking any required client credential.
            std::optional<Control> ParseControl(Bytes bytes) const
            {
                if (bytes.size() == PrivateHello && options.Listen && options.Security.Token)
                {
                    const auto hello = Control::Parse(bytes.first(Control::Size));
                    if (hello && hello->Action == Command::Hello && options.Security.Token->Matches(bytes.last(AccessToken::Size)))
                        return hello;
                    return {};
                }
                const auto control = Control::Parse(bytes);
                if (control && control->Action == Command::Hello && options.Security.Token)
                    return {};
                return control;
            }

            /// @param peer TCP connection.
            /// @param bytes Possible control frame.
            /// @return True if it is valid in this handshake state.
            bool ReadControl(const Link& peer, Bytes bytes)
            {
                const auto message = ParseControl(bytes);
                if (!message || message->Context != options.ContextID)
                    return false;
                if (options.Listen && !peer->Attempt)
                {
                    if (message->Action != Command::Hello || !Supports(message->Protocols, Transport::TCP) ||
                        !Supports(options.Protocols, message->Protocols))
                        return false;
                    peer->Protocols = message->Protocols;
                    peer->Attempt = message->Attempt;
                    peer->Token = Nonce();
                    if (!peer->Token)
                        return false;
                    if (peer->Protocols == Transport::Both)
                    {
                        tokens.emplace(peer->Token, peer);
                        return SendControl(peer, Command::Challenge, Transport::TCP);
                    }
                    if (!SendControl(peer, Command::Ready, Transport::TCP))
                        return false;
                    Admit(peer);
                    return true;
                }
                if (message->Attempt != peer->Attempt || message->Protocols != peer->Protocols)
                    return false;
                if (peer->Ready)
                    return message->Action == Command::Alive && message->Token == peer->Token;
                if (options.Listen)
                    return false;
                if (message->Action == Command::Challenge && peer->Protocols == Transport::Both && !peer->Token)
                {
                    peer->Token = message->Token;
                    tokens.emplace(peer->Token, peer);
                    return StartDatagram(peer);
                }
                if (message->Action != Command::Ready || (peer->Datagram && peer->Token != message->Token))
                    return false;
                peer->Token = message->Token;
                Admit(peer);
                return true;
            }

            /// @param bytes Padded discovery request. Never creates peer state.
            void ReplyToProbe(Bytes bytes)
            {
                const auto nonce = Probe::Parse(bytes, Probe::Query, options.ContextID);
                if (!nonce || !origin.address().is_v4() || origin.address().is_unspecified() || origin.address().is_multicast())
                    return;
                const auto prefix = Probe{ options.ContextID, nonce }.Encode(Probe::Reply);
                const std::array<asio::const_buffer, 2> reply = { asio::buffer(prefix), asio::buffer(listing) };
                asio::error_code error;
                datagrams.send_to(reply, origin, 0, error);
            }

            /// Receives one datagram at a time. The extra byte distinguishes
            /// an oversized truncated datagram from an exact maximum packet.
            void ReadDatagram()
            {
                datagrams.async_receive_from(asio::buffer(input), origin, [this](asio::error_code error, std::size_t count)
                {
                    if (state == NetworkState::Closed)
                        return;
                    if (!error && count < input.size() && count > TokenSize && (!options.Security.LANOnly || LocalAddress(origin.address())))
                    {
                        const Bytes bytes(input.data(), count);
                        io::MemoryStream stream(bytes);
                        Packet::Reader reader(stream);
                        std::uint64_t token = 0;
                        if (reader.Read(token))
                        {
                            if (options.Security.Local)
                                ReadProtected(token, bytes.subspan(TokenSize));
                            else if (!token && count == Probe::Size && !listing.empty())
                                ReplyToProbe(bytes);
                            else if (!token)
                                ReadAssociation(bytes);
                            else
                                ReadPacket(token, bytes.subspan(TokenSize));
                        }
                    }
                    if (state != NetworkState::Closed)
                        ReadDatagram();
                });
            }

            /// @param peer Outbound connection with its final UDP destination.
            /// @return False on credential or provider failure.
            bool StartDatagram(const Link& peer)
            {
                if (!options.Security.Local)
                {
                    SendControl(peer, peer->Reliable ? Command::Confirm : Command::Hello, Transport::UDP);
                    return true;
                }
                if (!OpenDatagram(peer, *peer->Datagram))
                    return false;
                AdvanceDatagram(peer);
                return !peer->Closed;
            }

            /// @param peer Pending connection.
            /// @param target Candidate UDP route. Only a verified confirmation commits the route.
            /// @return Whether the DTLS context is usable.
            bool OpenDatagram(const Link& peer, const UDP::endpoint& target)
            {
                auto channel = std::make_unique<SecureChannel>();
                SecureChannel* stream = peer->Reliable ? peer->Reliable->Cipher.get() : nullptr;
                if (peer->Reliable && (!stream || !stream->Ready() || !peer->Token))
                    return false;
                if (!channel->Datagram(options.Security, datagrams, target, stream ? peer->Token : 0, stream, cookies.get(), options.Datagrams.MaxPacketSize))
                    return false;
                peer->Cipher = std::move(channel);
                return true;
            }

            /// @param peer Unadmitted peer whose datagram handshake has input or a deadline.
            void AdvanceDatagram(const Link& peer)
            {
                const auto progress = peer->Cipher->Advance();
                peer->Cipher->Input({});
                if (progress == Progress::Cookie || progress == Progress::Failed)
                {
                    // A spoofed datagram must not be able to tear down a live TLS
                    // stream. The authenticated client can retry with its cookie.
                    peer->Cipher.reset();
                    if (!options.Listen || !peer->Reliable)
                        Drop(peer, Error::Authentication);
                }
                else if (progress == Progress::Done && !options.Listen)
                    SendControl(peer, peer->Reliable ? Command::Confirm : Command::Hello, Transport::UDP);
            }

            /// @param peer Negotiated UDP channel.
            /// @param bytes Control or application message.
            /// @return Whether the entire datagram was submitted.
            Result SendProtected(const Link& peer, Bytes bytes)
            {
                if (!peer->Cipher || !peer->Cipher->Ready())
                    return std::unexpected(Error::Authentication);
                const auto [progress, sent] = peer->Cipher->Write(bytes);
                if (progress == Progress::Write || progress == Progress::Read)
                    return std::unexpected(Error::QueueFull);
                if (progress != Progress::Done || sent != bytes.size())
                    return std::unexpected(Error::Disconnected);
                return {};
            }

            /// @param token Outer routing prefix, zero for standalone UDP.
            /// @param hello Whether the record could start a DTLS handshake.
            /// @return Existing association or a bounded provisional DTLS listener.
            Link Candidate(std::uint64_t token, bool hello)
            {
                if (token)
                {
                    const auto found = tokens.find(token);
                    if (found == tokens.end() || !found->second->Reliable)
                        return {};
                    const auto& peer = found->second;
                    if (peer->Cipher)
                        return peer->Cipher->Destination() == origin ? peer : Link();
                    if (!options.Listen || !hello || peer->Ready)
                        return {};
                    asio::error_code error;
                    const auto remote = peer->Reliable->Socket.remote_endpoint(error);
                    if (error || remote.address() != origin.address() || !OpenDatagram(peer, origin))
                        return {};
                    return peer;
                }
                for (const auto& [id, peer] : peers)
                {
                    if (!peer->Reliable && peer->Datagram == origin)
                        return peer;
                }
                if (!options.Listen || !hello || peers.size() >= options.MaxClients)
                    return {};
                const auto peer = Add(DescribeEndpoint(origin), Transport::UDP);
                peer->Datagram = origin;
                if (!OpenDatagram(peer, origin))
                {
                    Drop(peer, Error::Authentication);
                    return {};
                }
                return peer;
            }

            /// @param token Public routing hint, never sufficient to authenticate a message.
            /// @param bytes Complete encrypted UDP datagram after the routing hint.
            void ReadProtected(std::uint64_t token, Bytes bytes)
            {
                const auto peer = Candidate(token, bytes.size() >= 13 && bytes.front() == MBEDTLS_SSL_MSG_HANDSHAKE);
                if (!peer || !peer->Cipher)
                    return;
                auto& channel = *peer->Cipher;
                channel.Input(bytes);
                if (!channel.Ready())
                {
                    AdvanceDatagram(peer);
                    return;
                }
                const auto [progress, count] = channel.Read(plain);
                channel.Input({});
                if (progress == Progress::Failed)
                {
                    Drop(peer, Error::Disconnected);
                    return;
                }
                if (progress != Progress::Done || count >= plain.size())
                    return;
                const Bytes packet(plain.data(), count);
                if (PacketView::Parse(packet))
                    ReadPacket(peer->Token, packet);
                else
                    ReadAssociation(packet, peer);
            }

            /// @param token Association of this datagram.
            /// @param bytes Application packet without its transport prefix.
            void ReadPacket(std::uint64_t token, Bytes bytes)
            {
                const auto found = tokens.find(token);
                if (found == tokens.end())
                    return;
                const auto peer = found->second;
                if (bytes.size() > options.Datagrams.MaxPacketSize || !peer->Ready || peer->Datagram != origin)
                    return;
                if (const auto packet = PacketView::Parse(bytes))
                {
                    peer->LastUDP = Clock::now();
                    receiver->Receive(*packet, peer->Link, Transport::UDP);
                }
            }

            /// @param message UDP-only connection attempt. A duplicate retries the
            /// existing challenge instead of consuming another client slot.
            /// @param authenticated DTLS peer already verified at this endpoint.
            void Challenge(const Control& message, const Link& authenticated)
            {
                for (const auto& [id, peer] : peers)
                {
                    if (peer->Datagram == origin && peer->Attempt == message.Attempt)
                    {
                        if (peer->Protocols == Transport::UDP && !peer->Ready)
                            SendControl(peer, Command::Challenge, Transport::UDP);
                        return;
                    }
                }
                if (authenticated ? authenticated->Attempt != 0 : peers.size() >= options.MaxClients)
                    return;
                const auto peer = authenticated ? authenticated : Add(DescribeEndpoint(origin), Transport::UDP);
                peer->Attempt = message.Attempt;
                peer->Token = Nonce();
                if (!peer->Token)
                {
                    Drop(peer, Error::Identity);
                    return;
                }
                peer->Datagram = origin;
                tokens.emplace(peer->Token, peer);
                SendControl(peer, Command::Challenge, Transport::UDP);
            }

            /// @param peer Client confirming its UDP path.
            /// @return Whether this path was already bound or matches the TCP peer address.
            bool BindDatagram(const Link& peer)
            {
                if (peer->Datagram)
                    return peer->Datagram == origin;
                if (!peer->Reliable)
                    return false;
                asio::error_code error;
                const auto remote = peer->Reliable->Socket.remote_endpoint(error);
                if (error || remote.address() != origin.address())
                    return false;
                peer->Datagram = origin;
                return true;
            }

            /// @param bytes Control datagram. No association is made by IP alone.
            /// @param authenticated DTLS peer for this record, empty for plaintext contexts.
            void ReadAssociation(Bytes bytes, const Link& authenticated = {})
            {
                const auto message = ParseControl(bytes);
                if (!message || message->Context != options.ContextID || !Supports(message->Protocols, Transport::UDP) ||
                    !Supports(options.Protocols, message->Protocols))
                    return;
                if (authenticated && authenticated->Protocols != message->Protocols)
                    return;
                if (message->Action == Command::Hello && options.Listen && message->Protocols == Transport::UDP)
                {
                    Challenge(*message, authenticated);
                    return;
                }
                if (message->Action == Command::Challenge && !options.Listen && options.Protocols == Transport::UDP &&
                    message->Protocols == Transport::UDP && state == NetworkState::Connecting)
                {
                    const auto peer = peers.begin()->second;
                    if (peer->Datagram != origin || message->Attempt != peer->Attempt || (peer->Token && peer->Token != message->Token))
                        return;
                    peer->Token = message->Token;
                    tokens.emplace(peer->Token, peer);
                    SendControl(peer, Command::Confirm, Transport::UDP);
                    return;
                }
                const auto found = tokens.find(message->Token);
                if (found == tokens.end() || (authenticated && authenticated != found->second))
                    return;
                const auto peer = found->second;
                if (message->Protocols != peer->Protocols || message->Attempt != peer->Attempt)
                    return;
                if (options.Listen && message->Action == Command::Confirm)
                {
                    if (!BindDatagram(peer))
                        return;
                    if (peer->Reliable && peer->Ready)
                        return;
                    if (SendControl(peer, Command::Ready, peer->Reliable ? Transport::TCP : Transport::UDP))
                        Admit(peer);
                    return;
                }
                if (peer->Datagram != origin)
                    return;
                if (!options.Listen && message->Action == Command::Ready && !peer->Reliable)
                    Admit(peer);
                else if (peer->Ready && message->Action == Command::Alive)
                    peer->LastUDP = Clock::now();
                else if (peer->Ready && message->Action == Command::Goodbye && !peer->Reliable)
                    Drop(peer, Error::Disconnected);
            }

            asio::io_context io;                  ///< Outlives every socket and pending completion.
            TCP::acceptor acceptor;               ///< Open only when listening on TCP.
            UDP::socket datagrams;                ///< Optional shared nonblocking datagram socket.
            UDP::endpoint origin;                 ///< Sender of the current datagram.
            std::vector<std::uint8_t> input;      ///< UDP receive and oversize guard.
            std::map<std::uint64_t, Link> peers;  ///< Admitted and negotiating peers by serial.
            std::map<std::uint64_t, Link> tokens; ///< UDP association to peer.
            std::unique_ptr<Cookies> cookies;     ///< Stateless address verification for protected UDP listeners.
            std::vector<std::uint8_t> plain;      ///< Reused plaintext UDP reception buffer.
            std::uint64_t nextID = 1;             ///< Zero is the in-process client.
            Clock::time_point nextCheck = {};     ///< Deadline scan interval.
        };
    }

    std::expected<std::shared_ptr<TransportHost>, Error> TransportHost::Open(const OpenOptions& options, std::shared_ptr<PacketReceiver> receiver)
    {
        try
        {
            auto host = std::make_shared<SocketDriver>(options, std::move(receiver));
            if (const auto result = host->Start(); !result)
                return std::unexpected(result.error());
            return host;
        }
        catch (const std::exception& exception)
        {
            Logger::Error("network: startup failed, {}", exception.what());
            return std::unexpected(Error::OpenFailed);
        }
    }
}
