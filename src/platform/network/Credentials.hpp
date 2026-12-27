#pragma once

#include <foundry/network/Identity.hpp>

#include <mbedtls/x509_crt.h>

namespace foundry::network::detail
{
    /// A signing key persists across launches. The leaf certificate is rebuilt in memory.
    class Credentials
    {
    public:
        /// Prepare the provider's opaque objects.
        Credentials();
        /// Erase private key material on final release.
        ~Credentials();
        Credentials(const Credentials&) = delete;
        Credentials& operator=(const Credentials&) = delete;

        /// @param key DER private key, empty to generate a new P-256 pair.
        /// @return Whether the identity can sign a handshake.
        bool Initialize(std::span<const std::uint8_t> key);

        mbedtls_pk_context Key;       ///< Local signing key.
        mbedtls_x509_crt Certificate; ///< Self-issued leaf whose public key is the network identity.
        Fingerprint ID;               ///< Pin supplied to peers out of band.
    };

    /// @param certificate A parsed leaf.
    /// @param id Receives the hash of the public key.
    /// @return Whether the key was supported and hashed successfully.
    bool Identify(const mbedtls_x509_crt& certificate, Fingerprint& id) noexcept;
}
