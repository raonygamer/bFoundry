#include "SecureChannel.hpp"

#include "Credentials.hpp"

#include <mbedtls/platform_util.h>

#include <algorithm>

namespace foundry::network::detail
{
    namespace
    {
        /// @param status Provider return code.
        /// @return Action for the socket reactor.
        Progress WaitFor(int status) noexcept
        {
            switch (status)
            {
            case MBEDTLS_ERR_SSL_WANT_READ:
                return Progress::Read;
            case MBEDTLS_ERR_SSL_WANT_WRITE:
                return Progress::Write;
            case MBEDTLS_ERR_SSL_HELLO_VERIFY_REQUIRED:
                return Progress::Cookie;
            default:
                return Progress::Failed;
            }
        }
    }

    Cookies::Cookies()
    {
        mbedtls_ssl_cookie_init(&Context);
        Ready = !mbedtls_ssl_cookie_setup(&Context);
    }

    Cookies::~Cookies()
    {
        mbedtls_ssl_cookie_free(&Context);
    }

    SecureChannel::SecureChannel()
    {
        mbedtls_ssl_config_init(&config);
        mbedtls_ssl_init(&session);
    }

    SecureChannel::~SecureChannel()
    {
        mbedtls_ssl_free(&session);
        mbedtls_ssl_config_free(&config);
    }

    bool SecureChannel::Stream(const NetworkSecurity& policy, bool server, asio::ip::tcp::socket& socket)
    {
        asio::error_code error;
        socket.non_blocking(true, error);
        tcp = &socket;
        return !error && Configure(policy, server, nullptr, nullptr);
    }

    bool SecureChannel::Datagram(const NetworkSecurity& policy, asio::ip::udp::socket& socket, const asio::ip::udp::endpoint& peer, std::uint64_t token, SecureChannel* stream, Cookies* cookies, std::size_t budget)
    {
        udp = &socket;
        destination = peer;
        for (unsigned i = 0; i < prefix.size(); ++i)
            prefix[i] = static_cast<std::uint8_t>(token >> (8 * i));
        if (budget > Maximum || !Configure(policy, cookies != nullptr, stream, cookies))
            return false;
        mbedtls_ssl_set_mtu(&session, static_cast<std::uint16_t>(std::max(Handshake, budget + Overhead)));
        mbedtls_ssl_set_timer_cb(&session, this, SetTimer, Timer);
        if (cookies)
        {
            const auto address = peer.address().to_string() + ":" + std::to_string(peer.port());
            if (mbedtls_ssl_set_client_transport_id(&session, reinterpret_cast<const unsigned char*>(address.data()), address.size()))
                return false;
        }
        return true;
    }

    bool SecureChannel::Configure(const NetworkSecurity& policy, bool server, SecureChannel* stream, Cookies* cookies)
    {
        if (!policy.Local || !policy.Local->keys || (!server && !policy.ExpectedServer))
            return false;
        credentials = policy.Local->keys;
        expected = policy.ExpectedServer;
        if (mbedtls_ssl_config_defaults(&config, server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT, udp ? MBEDTLS_SSL_TRANSPORT_DATAGRAM : MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT))
            return false;
        const auto version = udp ? MBEDTLS_SSL_VERSION_TLS1_2 : MBEDTLS_SSL_VERSION_TLS1_3;
        mbedtls_ssl_conf_min_tls_version(&config, version);
        mbedtls_ssl_conf_max_tls_version(&config, version);
        mbedtls_ssl_conf_session_tickets(&config, MBEDTLS_SSL_SESSION_TICKETS_DISABLED);
        if (udp)
        {
            mbedtls_ssl_conf_dtls_anti_replay(&config, MBEDTLS_SSL_ANTI_REPLAY_ENABLED);
            mbedtls_ssl_conf_handshake_timeout(&config, 300, 4800);
            if (cookies)
            {
                if (!cookies->Ready)
                    return false;
                mbedtls_ssl_conf_dtls_cookies(&config, mbedtls_ssl_cookie_write, mbedtls_ssl_cookie_check, &cookies->Context);
            }
        }
        else
        {
            mbedtls_ssl_conf_new_session_tickets(&config, 0);
            mbedtls_ssl_conf_tls13_key_exchange_modes(&config, MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL);
        }
        if (stream)
        {
            if (!Bind(*stream))
                return false;
        }
        else
        {
            if (udp)
            {
                static constexpr int Suites[] = { MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, 0 };
                mbedtls_ssl_conf_ciphersuites(&config, Suites);
            }
            mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_REQUIRED);
            mbedtls_ssl_conf_ca_chain(&config, &credentials->Certificate, nullptr);
            mbedtls_ssl_conf_verify(&config, Verify, this);
            if (mbedtls_ssl_conf_own_cert(&config, &credentials->Certificate, &credentials->Key))
                return false;
        }
        if (mbedtls_ssl_setup(&session, &config))
            return false;
        if (!stream && !server && mbedtls_ssl_set_hostname(&session, "foundry.local"))
            return false;
        mbedtls_ssl_set_bio(&session, this, Send, Receive, nullptr);
        return true;
    }

    bool SecureChannel::Bind(SecureChannel& stream)
    {
        if (!stream.Ready() || !stream.tcp)
            return false;
        // RFC 8446 section 7.5. Export from the completed TLS handshake only.
        // The clear routing prefix alone confers no right to use this channel.
        constexpr std::string_view Label = "EXPORTER-bFoundry-DTLS-v1";
        static constexpr unsigned char Name[] = "foundry-datagrams";
        static constexpr int Suites[] = { MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256, 0 };
        mbedtls_ssl_conf_ciphersuites(&config, Suites);
        std::array<std::uint8_t, 32> secret;
        const bool bound = !mbedtls_ssl_export_keying_material(&stream.session, secret.data(), secret.size(), Label.data(), Label.size(), prefix.data(), prefix.size(), 1) &&
                           !mbedtls_ssl_conf_psk(&config, secret.data(), secret.size(), Name, sizeof(Name) - 1);
        mbedtls_platform_zeroize(secret.data(), secret.size());
        if (bound)
            remote = stream.Remote();
        return bound;
    }

    int SecureChannel::Verify(void* data, mbedtls_x509_crt* certificate, int depth, std::uint32_t* flags)
    {
        auto& channel = *static_cast<SecureChannel*>(data);
        Fingerprint id;
        if (depth || certificate->next || mbedtls_x509_crt_get_ca_istrue(certificate) ||
            !Identify(*certificate, id) || (channel.expected && *channel.expected != id))
            return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
        // These keys identify installations directly. Only the missing public
        // issuer is expected. TLS still verifies key possession, name and usage.
        *flags &= ~static_cast<std::uint32_t>(MBEDTLS_X509_BADCERT_NOT_TRUSTED);
        channel.remote = id;
        return 0;
    }

    Progress SecureChannel::Advance()
    {
        if (ready)
            return Progress::Done;
        const auto result = mbedtls_ssl_handshake(&session);
        if (result)
            return WaitFor(result);
        if (remote == Fingerprint{})
            return Progress::Failed;
        ready = true;
        return Progress::Done;
    }

    std::pair<Progress, std::size_t> SecureChannel::Read(std::span<std::uint8_t> destinationBuffer)
    {
        const int result = mbedtls_ssl_read(&session, destinationBuffer.data(), destinationBuffer.size());
        if (result <= 0)
            return { WaitFor(result), 0 };
        return { Progress::Done, static_cast<std::size_t>(result) };
    }

    std::pair<Progress, std::size_t> SecureChannel::Write(std::span<const std::uint8_t> source)
    {
        lost = false;
        const int result = mbedtls_ssl_write(&session, source.data(), source.size());
        if (lost)
            return { Progress::Write, 0 };
        if (result <= 0)
            return { WaitFor(result), 0 };
        return { Progress::Done, static_cast<std::size_t>(result) };
    }

    void SecureChannel::Input(std::span<const std::uint8_t> packet) noexcept
    {
        input = packet;
    }

    bool SecureChannel::Ready() const noexcept
    {
        return ready;
    }

    const Fingerprint& SecureChannel::Remote() const noexcept
    {
        return remote;
    }

    const asio::ip::udp::endpoint& SecureChannel::Destination() const noexcept
    {
        return destination;
    }
}
