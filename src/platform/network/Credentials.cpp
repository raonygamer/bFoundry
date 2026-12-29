#include "Credentials.hpp"

#include <mbedtls/constant_time.h>
#include <psa/crypto.h>
#include <psa/crypto_extra.h>

namespace foundry::network
{
    namespace
    {
        /// The runtime owns a single provider for the lifetime of its networking API.
        struct Provider
        {
            bool Ready = psa_crypto_init() == PSA_SUCCESS; ///< Initialization is serialized on the title thread.

            /// Release the library's volatile key slots when bFoundry unloads.
            ~Provider()
            {
                if (Ready)
                    mbedtls_psa_crypto_free();
            }
        };

        /// @return Whether the provider is available for the lifetime of this runtime.
        bool Available() noexcept
        {
            static const Provider Service;
            return Service.Ready;
        }

        /// @param key Empty private key context.
        /// @return Whether the provider generated an exportable signing key for this profile.
        bool GenerateKey(mbedtls_pk_context& key)
        {
            psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
            psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
            psa_set_key_bits(&attributes, 256);
            psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_HASH | PSA_KEY_USAGE_EXPORT);
            psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
            mbedtls_svc_key_id_t id = MBEDTLS_SVC_KEY_ID_INIT;
            const auto status = psa_generate_key(&attributes, &id);
            psa_reset_key_attributes(&attributes);
            if (status != PSA_SUCCESS)
                return false;
            const int result = mbedtls_pk_copy_from_psa(id, &key);
            psa_destroy_key(id);
            return !result;
        }

        /// @param leaf Certificate builder borrowing the local signing key.
        /// @param credential Key and parsed public identity.
        /// @return Whether the certificate was issued for this key.
        bool Issue(mbedtls_x509write_cert& leaf, detail::Credentials& credential)
        {
            std::array<std::uint8_t, 16> serial;
            if (!RandomBytes(serial))
                return false;
            serial.front() = (serial.front() & 0x7f) | 1;
            mbedtls_x509write_crt_set_md_alg(&leaf, MBEDTLS_MD_SHA256);
            mbedtls_x509write_crt_set_subject_key(&leaf, &credential.Key);
            mbedtls_x509write_crt_set_issuer_key(&leaf, &credential.Key);
            mbedtls_x509write_crt_set_version(&leaf, MBEDTLS_X509_CRT_VERSION_3);
            if (mbedtls_x509write_crt_set_serial_raw(&leaf, serial.data(), serial.size()) ||
                mbedtls_x509write_crt_set_subject_name(&leaf, "CN=foundry.local") ||
                mbedtls_x509write_crt_set_issuer_name(&leaf, "CN=foundry.local") ||
                mbedtls_x509write_crt_set_validity(&leaf, "20200101000000", "99991231235959") ||
                mbedtls_x509write_crt_set_basic_constraints(&leaf, 0, -1) ||
                mbedtls_x509write_crt_set_key_usage(&leaf, MBEDTLS_X509_KU_DIGITAL_SIGNATURE))
                return false;
            std::array<std::uint8_t, 1024> der;
            const int length = mbedtls_x509write_crt_der(&leaf, der.data(), der.size());
            if (length <= 0)
                return false;
            return !mbedtls_x509_crt_parse_der(&credential.Certificate, der.data() + der.size() - length, length) &&
                   !mbedtls_pk_check_pair(&credential.Certificate.pk, &credential.Key) &&
                   detail::Identify(credential.Certificate, credential.ID);
        }
    }

    bool AccessToken::Matches(std::span<const std::uint8_t> presented) const noexcept
    {
        return presented.size() == Bytes.size() && mbedtls_ct_memcmp(Bytes.data(), presented.data(), Bytes.size()) == 0;
    }

    bool RandomBytes(std::span<std::uint8_t> output) noexcept
    {
        return !output.empty() && Available() && psa_generate_random(output.data(), output.size()) == PSA_SUCCESS;
    }
}

namespace foundry::network::detail
{
    Credentials::Credentials()
    {
        mbedtls_pk_init(&Key);
        mbedtls_x509_crt_init(&Certificate);
    }

    Credentials::~Credentials()
    {
        mbedtls_x509_crt_free(&Certificate);
        mbedtls_pk_free(&Key);
    }

    bool Credentials::Initialize(std::span<const std::uint8_t> key)
    {
        if (!Available())
            return false;
        if (key.empty())
        {
            if (!GenerateKey(Key))
                return false;
        }
        else if (mbedtls_pk_parse_key(&Key, key.data(), key.size(), nullptr, 0))
            return false;
        mbedtls_x509write_cert leaf;
        mbedtls_x509write_crt_init(&leaf);
        const bool issued = Issue(leaf, *this);
        mbedtls_x509write_crt_free(&leaf);
        return issued;
    }

    bool Identify(const mbedtls_x509_crt& certificate, Fingerprint& id) noexcept
    {
        if (mbedtls_pk_get_bitlen(&certificate.pk) != 256 ||
            !mbedtls_pk_can_do_psa(&certificate.pk, PSA_ALG_ECDSA(PSA_ALG_SHA_256), PSA_KEY_USAGE_VERIFY_HASH))
            return false;
        std::size_t size = 0;
        return psa_hash_compute(PSA_ALG_SHA_256, certificate.pk_raw.p, certificate.pk_raw.len, id.Bytes.data(), id.Bytes.size(), &size) == PSA_SUCCESS &&
               size == id.Bytes.size() && id != Fingerprint{};
    }
}
